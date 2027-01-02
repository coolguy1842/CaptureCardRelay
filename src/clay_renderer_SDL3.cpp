#include <clay_renderer_SDL3.hpp>
#include <cstddef>
#include <cstring>
#include <stack>
#include <unordered_map>

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define SDL_CLAY_RGBA(clayColor) static_cast<Uint8>((clayColor).r), static_cast<Uint8>((clayColor).g), static_cast<Uint8>((clayColor).b), static_cast<Uint8>((clayColor).a)

Clay_Dimensions SDL_MeasureText(Clay_StringSlice text, Clay_TextElementConfig* config, void* userData) {
    std::vector<TTF_Font*>& fonts = *reinterpret_cast<std::vector<TTF_Font*>*>(userData);
    TTF_Font* font                = fonts.at(config->fontId);
    int width                     = 0;
    int height                    = 0;

    TTF_SetFontSize(font, config->fontSize);
    if(!TTF_GetStringSize(font, text.chars, static_cast<size_t>(text.length), &width, &height)) {
        SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to measure text: %s", SDL_GetError());
    }

    return Clay_Dimensions{
        .width  = static_cast<float>(width),
        .height = static_cast<float>(height),
    };
}

namespace {
/* Global for convenience. Even in 4K this is enough for smooth curves (low radius or rect size coupled with
 * no AA or low resolution might make it appear as jagged curves) */
const size_t NUM_CIRCLE_SEGMENTS = 16;
}; // namespace

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
void SDL_Clay_RenderArc(Clay_SDL3RendererData* rendererData, const SDL_FPoint& center, const float& radius, const float& startAngle, const float& endAngle, const float& thickness, const Clay_Color& color) {
    SDL_SetRenderDrawColor(rendererData->renderer, SDL_CLAY_RGBA(color));

    const float radStart = startAngle * (SDL_PI_F / 180.0f);
    const float radEnd   = endAngle * (SDL_PI_F / 180.0f);

    const size_t numCircleSegments = SDL_max(NUM_CIRCLE_SEGMENTS, (radius * 1.5f)); // increase circle segments for larger circles, 1.5 is arbitrary.

    const float angleStep     = (radEnd - radStart) / static_cast<float>(numCircleSegments);
    const float thicknessStep = 0.4f; // arbitrary value to avoid overlapping lines. Changing THICKNESS_STEP or numCircleSegments might cause artifacts.

    // NOLINTNEXTLINE(clang-analyzer-security.FloatLoopCounter,bugprone-float-loop-counter)
    for(float t = thicknessStep; t < thickness - thicknessStep; t += thicknessStep) {
        std::vector<SDL_FPoint> points(numCircleSegments + 1);
        const float clampedRadius = SDL_max(radius - t, 1.0f);

        for(size_t i = 0; i <= numCircleSegments; i++) {
            const float angle = radStart + (static_cast<float>(i) * angleStep);
            points.at(i)      = SDL_FPoint{
                .x = SDL_roundf(center.x + (SDL_cosf(angle) * clampedRadius)),
                .y = SDL_roundf(center.y + (SDL_sinf(angle) * clampedRadius)),
            };
        }

        SDL_RenderLines(rendererData->renderer, points.data(), static_cast<int>(points.size()));
    }
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
void SDL_Clay_RenderFilledArc(Clay_SDL3RendererData* rendererData, const SDL_FPoint& center, const float& radius, const float& startAngle, const float& endAngle, const Clay_Color& _color) {
    const SDL_FColor color = { _color.r / 255, _color.g / 255, _color.b / 255, _color.a / 255 };
    size_t indexCount      = 0;
    size_t vertexCount     = 0;

    const float radStart = startAngle * (SDL_PI_F / 180.0f);
    const float radEnd   = endAngle * (SDL_PI_F / 180.0f);

    const size_t numCircleSegments = SDL_max(NUM_CIRCLE_SEGMENTS, (radius * 1.5f));

    const float angleStep = (radEnd - radStart) / (float)numCircleSegments;

    const size_t totalVertices = 2 + numCircleSegments;
    const size_t totalIndices  = 3 + (numCircleSegments * 3);

    std::vector<SDL_Vertex> vertices(totalVertices);
    std::vector<int> indices(totalIndices);

    const float clampedRadius  = SDL_max(radius, 1.0f);
    vertices.at(vertexCount++) = { .position = { center.x, center.y }, .color = color, .tex_coord = { 0, 0 } };

    for(size_t i = 0; i <= numCircleSegments; i++) {
        const float angle = radStart + (static_cast<float>(i) * angleStep);
        float x           = center.x + (SDL_cosf(angle) * clampedRadius);
        float y           = center.y + (SDL_sinf(angle) * clampedRadius);

        vertices.at(vertexCount++) = { .position = { x, y }, .color = color, .tex_coord = { 0, 0 } };
        if(vertexCount > 1) {
            indices.at(indexCount++) = 0;
            indices.at(indexCount++) = static_cast<int>(vertexCount - 1);
            indices.at(indexCount++) = static_cast<int>(vertexCount - 2);
        }
    }

    SDL_RenderGeometry(rendererData->renderer, nullptr, vertices.data(), static_cast<int>(vertexCount), indices.data(), static_cast<int>(indexCount));
}

void SDL_Clay_RenderFillRoundedRect(Clay_SDL3RendererData* rendererData, const SDL_FRect& rect, const Clay_CornerRadius& radius, const Clay_Color& color) {
    SDL_SetRenderDrawColor(rendererData->renderer, SDL_CLAY_RGBA(color));

    const float minRadius                = CLAY__MIN(rect.w, rect.h) / 2.0f;
    const Clay_CornerRadius clampedRadii = {
        .topLeft     = CLAY__MIN(radius.topLeft, minRadius),
        .topRight    = CLAY__MIN(radius.topRight, minRadius),
        .bottomLeft  = CLAY__MIN(radius.bottomLeft, minRadius),
        .bottomRight = CLAY__MIN(radius.bottomRight, minRadius),
    };

    const float top    = CLAY__MAX(clampedRadii.topLeft, clampedRadii.topRight);
    const float bottom = CLAY__MAX(clampedRadii.bottomLeft, clampedRadii.bottomRight);

    const float topX    = rect.x + clampedRadii.topLeft;
    const float bottomX = rect.x + clampedRadii.bottomLeft;
    const float y       = rect.y + top;

    const float topWidth    = rect.w - (clampedRadii.topLeft + clampedRadii.topRight);
    const float bottomWidth = rect.w - (clampedRadii.bottomLeft + clampedRadii.bottomRight);

    const float height = rect.h - (top + bottom);

    {
        const SDL_FRect topRect = { .x = topX, .y = rect.y, .w = topWidth, .h = top };

        if(clampedRadii.topLeft > 0.0f) {
            SDL_Clay_RenderFilledArc(rendererData, { topX, y }, clampedRadii.topLeft, 180.0f, 270.0f, color); // top left
        }

        SDL_RenderFillRect(rendererData->renderer, &topRect);

        if(clampedRadii.topRight > 0.0f) {
            SDL_Clay_RenderFilledArc(rendererData, { topX + topWidth, y }, clampedRadii.topRight, 270.0f, 360.0f, color); // top right
        }
    }

    {
        const SDL_FRect middleRect = { .x = rect.x, .y = y, .w = rect.w, .h = height };
        SDL_RenderFillRect(rendererData->renderer, &middleRect);
    }

    {
        const SDL_FRect bottomRect = { .x = bottomX, .y = y + height, .w = bottomWidth, .h = bottom };

        if(clampedRadii.bottomLeft > 0.0f) {
            SDL_Clay_RenderFilledArc(rendererData, { bottomX, y + height }, clampedRadii.bottomLeft, 90.0f, 180.0f, color); // bottom left
        }

        SDL_RenderFillRect(rendererData->renderer, &bottomRect);

        if(clampedRadii.bottomRight > 0.0f) {
            SDL_Clay_RenderFilledArc(rendererData, { bottomX + bottomWidth, y + height }, clampedRadii.bottomRight, 0.0f, 90.0f, color); // bottom right
        }
    }
}

bool SDL_Clay_FRectEqual(const SDL_FRect& a, const SDL_FRect& b) {
    return a.x == b.x &&
           a.y == b.y &&
           a.w == b.w &&
           a.h == b.h;
}

namespace {
// Clay_ElementID.id: text
std::unordered_map<uint32_t, TTF_Text*> s_textMap;
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
std::stack<SDL_Rect> s_scissorStack;
}; // namespace

void SDL_Clay_Exit() {
    while(!s_scissorStack.empty()) {
        s_scissorStack.pop();
    }

    for(auto pair : s_textMap) {
        TTF_DestroyText(pair.second);
    }

    s_textMap.clear();
}

void SDL_Clay_RenderClayCommands(Clay_SDL3RendererData* rendererData, Clay_RenderCommandArray* rcommands) {
    for(int32_t i = 0; i < rcommands->length; i++) {
        const Clay_RenderCommand* rcmd      = Clay_RenderCommandArray_Get(rcommands, i);
        const Clay_BoundingBox bounding_box = rcmd->boundingBox;
        const SDL_FRect rect                = { (float)((int)bounding_box.x), (float)((int)bounding_box.y), (float)((int)bounding_box.width), (float)((int)bounding_box.height) };

        switch(rcmd->commandType) {
        case CLAY_RENDER_COMMAND_TYPE_RECTANGLE: {
            const Clay_RectangleRenderData* config = &rcmd->renderData.rectangle;
            SDL_SetRenderDrawBlendMode(rendererData->renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(rendererData->renderer, SDL_CLAY_RGBA(config->backgroundColor));

            if(
                config->cornerRadius.topLeft > 0 ||
                config->cornerRadius.topRight > 0 ||
                config->cornerRadius.bottomLeft > 0 ||
                config->cornerRadius.bottomRight > 0
            ) {
                SDL_Clay_RenderFillRoundedRect(rendererData, rect, config->cornerRadius, config->backgroundColor);
                break;
            }

            SDL_RenderFillRect(rendererData->renderer, &rect);
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_TEXT: {
            const Clay_TextRenderData* config = &rcmd->renderData.text;

            TTF_Font* font = rendererData->fonts.at(config->fontId);
            TTF_SetFontSize(font, config->fontSize);

            auto it = s_textMap.find(rcmd->id);
            if(it == s_textMap.end()) {
                TTF_Text* text = TTF_CreateText(rendererData->textEngine, font, config->stringContents.chars, static_cast<size_t>(config->stringContents.length));
                TTF_SetTextColor(text, SDL_CLAY_RGBA(config->textColor));

                it = s_textMap.emplace(rcmd->id, text).first;
            }
            else {
                TTF_Text* text = it->second;
                TTF_SetTextColor(text, SDL_CLAY_RGBA(config->textColor));
                TTF_SetTextString(it->second, config->stringContents.chars, static_cast<size_t>(config->stringContents.length));
            }

            TTF_DrawRendererText(it->second, rect.x, rect.y);

            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_BORDER: {
            const Clay_BorderRenderData* config = &rcmd->renderData.border;

            const float minRadius                = SDL_min(rect.w, rect.h) / 2.0f;
            const Clay_CornerRadius clampedRadii = {
                .topLeft     = SDL_min(config->cornerRadius.topLeft, minRadius),
                .topRight    = SDL_min(config->cornerRadius.topRight, minRadius),
                .bottomLeft  = SDL_min(config->cornerRadius.bottomLeft, minRadius),
                .bottomRight = SDL_min(config->cornerRadius.bottomRight, minRadius),
            };

            // edges
            SDL_SetRenderDrawColor(rendererData->renderer, SDL_CLAY_RGBA(config->color));
            if(config->width.left > 0) {
                const float starting_y = rect.y + clampedRadii.topLeft - 1;
                const float length     = rect.h - clampedRadii.topLeft - clampedRadii.bottomLeft + 1;
                const SDL_FRect line   = { .x = rect.x, .y = starting_y, .w = static_cast<float>(config->width.left), .h = length };

                SDL_RenderFillRect(rendererData->renderer, &line);
            }

            if(config->width.right > 0) {
                const float starting_x = rect.x + rect.w - static_cast<float>(config->width.right) - 0.5f;
                const float starting_y = rect.y + clampedRadii.topRight - 1;
                const float length     = rect.h - clampedRadii.topRight - clampedRadii.bottomRight + 2;
                const SDL_FRect line   = { .x = starting_x, .y = starting_y, .w = static_cast<float>(config->width.right), .h = length };

                SDL_RenderFillRect(rendererData->renderer, &line);
            }

            if(config->width.top > 0) {
                const float starting_x = rect.x + clampedRadii.topLeft - 1;
                const float length     = rect.w - clampedRadii.topLeft - clampedRadii.topRight + 1;
                const SDL_FRect line   = { .x = starting_x, .y = rect.y, .w = length, .h = static_cast<float>(config->width.top) };

                SDL_RenderFillRect(rendererData->renderer, &line);
            }

            if(config->width.bottom > 0) {
                const float starting_x = rect.x + clampedRadii.bottomLeft - 1;
                const float starting_y = rect.y + rect.h - static_cast<float>(config->width.bottom);
                const float length     = rect.w - clampedRadii.bottomLeft - clampedRadii.bottomRight + 2;

                const SDL_FRect line = { .x = starting_x, .y = starting_y, .w = length, .h = static_cast<float>(config->width.bottom) };
                SDL_RenderFillRect(rendererData->renderer, &line);
            }

            // corners
            if(config->cornerRadius.topLeft > 0) {
                const float centerX = rect.x + clampedRadii.topLeft - 0.5f;
                const float centerY = rect.y + clampedRadii.topLeft - 0.5f;

                SDL_Clay_RenderArc(rendererData, { .x = centerX, .y = centerY }, clampedRadii.topLeft, 180.0f, 270.0f, config->width.top, config->color);
            }

            if(config->cornerRadius.topRight > 0) {
                const float centerX = rect.x + rect.w - clampedRadii.topRight - 1.5f;
                const float centerY = rect.y + clampedRadii.topRight - 0.5f;

                SDL_Clay_RenderArc(rendererData, { .x = centerX, .y = centerY }, clampedRadii.topRight, 270.0f, 360.0f, config->width.top, config->color);
            }

            if(config->cornerRadius.bottomLeft > 0) {
                const float centerX = rect.x + clampedRadii.bottomLeft - 0.5f;
                const float centerY = rect.y + rect.h - clampedRadii.bottomLeft - 0.5f;

                SDL_Clay_RenderArc(rendererData, { centerX, centerY }, clampedRadii.bottomLeft, 90.0f, 180.0f, config->width.bottom, config->color);
            }

            if(config->cornerRadius.bottomRight > 0) {
                const float centerX = rect.x + rect.w - clampedRadii.bottomRight - 1.5f;
                const float centerY = rect.y + rect.h - clampedRadii.bottomRight - 0.5f;

                SDL_Clay_RenderArc(rendererData, { centerX, centerY }, clampedRadii.bottomRight, 0.0f, 90.0f, config->width.bottom, config->color);
            }

            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START: {
            const Clay_BoundingBox bounds = rcmd->boundingBox;

            if(!s_scissorStack.empty()) {
                const SDL_Rect parent = s_scissorStack.top();

                const int minX = SDL_max(parent.x, bounds.x);
                const int maxX = SDL_min(parent.x + parent.w, bounds.x + bounds.width);

                if(maxX - minX < 1) {
                    s_scissorStack.push({ 0, 0, 0, 0 });
                    // NOLINTNEXTLINE(cppcoreguidelines-avoid-goto)
                    goto setRect;
                }

                const int minY = SDL_max(parent.y, bounds.y);
                const int maxY = SDL_min(parent.y + parent.h, bounds.y + bounds.height);
                if(maxY - minY < 1) {
                    s_scissorStack.push({ 0, 0, 0, 0 });
                    // NOLINTNEXTLINE(cppcoreguidelines-avoid-goto)
                    goto setRect;
                }

                const SDL_Rect scissor = {
                    .x = minX,
                    .y = minY,
                    .w = maxX - minX,
                    .h = SDL_max(1, maxY - minY),
                };

                s_scissorStack.push(scissor);
            }
            else {
                s_scissorStack.push({ (int)bounds.x, (int)bounds.y, (int)bounds.width, (int)bounds.height });
            }

        setRect:
            SDL_SetRenderClipRect(rendererData->renderer, &s_scissorStack.top());

            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END: {
            if(s_scissorStack.empty()) {
                break;
            }

            s_scissorStack.pop();
            SDL_SetRenderClipRect(rendererData->renderer, !s_scissorStack.empty() ? &s_scissorStack.top() : nullptr);

            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_IMAGE: {
            auto* texture = reinterpret_cast<SDL_Texture*>(rcmd->renderData.image.imageData);

            const SDL_FRect dest = { rect.x, rect.y, rect.w, rect.h };
            SDL_RenderTexture(rendererData->renderer, texture, nullptr, &dest);

            break;
        }
        default: {
            SDL_Log("Unknown render command type: %d", rcmd->commandType);
            break;
        }
        }
    }
}