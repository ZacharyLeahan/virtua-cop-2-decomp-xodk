#include <SDL3/SDL.h>
#include "render.h"

static uint32_t frame_number;

uint32_t plat_frame_count(void)
{
    return frame_number;
}

/* Generate an indexed sight to exercise the same keyed sprite path as the HUD. */
static int upload_sight(void)
{
    uint8_t pixels[17 * 17] = {0};
    uint32_t palette[256] = {0, 0x00ffff80};
    HglTexEntry entry = {.w = 17, .h = 17, .flags = HGL_TEXF_DYNAMIC};
    for (int i = 0; i < 17; i++) {
        if (i < 6 || i > 10) {
            pixels[8 * 17 + i] = 1;
            pixels[i * 17 + 8] = 1;
        }
    }
    return r_upload_textures(pixels, palette, &entry, 1, 1, 0);
}

static bool draw_frame(SDL_Renderer *renderer, SDL_Texture **atlas, const RFrame *frame)
{
    static const int indices[] = {0, 1, 3, 1, 2, 3};
    SDL_SetRenderDrawColorFloat(renderer, frame->clear[0], frame->clear[1], frame->clear[2], 1);
    SDL_RenderClear(renderer);
    for (int i = 0; i < frame->nbatches; i++) {
        const RBatch *batch = &frame->batches[i];
        RPage *page = r_page(batch->page);
        if (!page || !page->live)
            return false;
        SDL_Texture **texture = &atlas[batch->page];
        if (page->dirty || !*texture) {
            SDL_DestroyTexture(*texture);
            *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                         SDL_TEXTUREACCESS_STATIC, page->size, page->size);
            if (!*texture || !SDL_UpdateTexture(*texture, NULL, page->rgba, page->size * 4))
                return false;
            SDL_SetTextureBlendMode(*texture, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(*texture, SDL_SCALEMODE_NEAREST);
            page->dirty = 0;
        }
        for (int q = 0; q < batch->count; q++) {
            SDL_Vertex vertices[4];
            const RVertex *v = &frame->verts[(batch->first + q) * 4];
            for (int j = 0; j < 4; j++) {
                vertices[j].position = (SDL_FPoint){v[j].x, v[j].y};
                vertices[j].tex_coord = (SDL_FPoint){v[j].u, v[j].v};
                vertices[j].color = (SDL_FColor){v[j].mul[0] / 255.f, v[j].mul[1] / 255.f,
                                                v[j].mul[2] / 255.f, v[j].mul[3] / 255.f};
            }
            if (!SDL_RenderGeometry(renderer, *texture, vertices, 4, indices, 6))
                return false;
        }
    }
    return true;
}

static float aim_axis(SDL_Gamepad *pad, SDL_GamepadAxis axis)
{
    int value = SDL_GetGamepadAxis(pad, axis);
    return SDL_abs(value) < 6000 ? 0.f : value / 32768.f;
}

int main(void)
{
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Gamepad *pad = NULL;
    SDL_Texture *atlas[R_MAX_PAGES] = {0};
    ROptions options;
    float x = 320, y = 240;
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD) ||
        !SDL_CreateWindowAndRenderer("Virtua Cop 2", 640, 480, 0, &window, &renderer))
        return 1;
    SDL_SetRenderLogicalPresentation(renderer, 640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_SetRenderVSync(renderer, 1);
    r_default_options(&options);
    options.page_size = 256;
    r_init(&options);
    bool running = upload_sight() == 0;
    bool ok = running;
    Uint64 last = SDL_GetTicks();
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT)
                running = false;
            if (event.type == SDL_EVENT_GAMEPAD_ADDED && !pad)
                pad = SDL_OpenGamepad(event.gdevice.which);
            if (event.type == SDL_EVENT_GAMEPAD_REMOVED && pad &&
                event.gdevice.which == SDL_GetGamepadID(pad)) {
                SDL_CloseGamepad(pad);
                pad = NULL;
            }
        }
        Uint64 now = SDL_GetTicks();
        float step = SDL_min(now - last, 100) * 0.36f;
        last = now;
        bool trigger = false;
        if (pad) {
            x = SDL_clamp(x + step * aim_axis(pad, SDL_GAMEPAD_AXIS_LEFTX), 0.f, 639.f);
            y = SDL_clamp(y + step * aim_axis(pad, SDL_GAMEPAD_AXIS_LEFTY), 0.f, 479.f);
            trigger = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 8000;
        }
        const int32_t background[4] = {trigger ? 88 : 16, 48, 32, 0};
        r_set_back_color(background);
        r_begin_frame();
        HglSprite sight = {.flags = 1, .tex = 1, .x0 = x - 17, .y0 = y - 17,
                           .x1 = x + 17, .y1 = y + 17};
        if (r_draw_sprite(&sight) || !draw_frame(renderer, atlas, r_build_frame())) {
            ok = false;
            break;
        }
        SDL_SetRenderDrawColor(renderer, 232, 240, 244, 255);
        SDL_RenderDebugText(renderer, 40, 40, "Virtua Cop 2 / Xbox renderer test");
        SDL_RenderDebugText(renderer, 40, 424, "Left stick: aim    Right trigger: flash");
        SDL_RenderPresent(renderer);
        ++frame_number;
    }
    if (!ok)
        SDL_Log("Xbox renderer test failed: %s", SDL_GetError());
    r_shutdown();
    SDL_CloseGamepad(pad);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return ok ? 0 : 1;
}
