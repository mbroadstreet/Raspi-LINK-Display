#pragma once

#include "Config.h"
#include "LinkDisplayState.h"

#include <SDL.h>
#include <SDL_ttf.h>

#include <array>
#include <cstdint>
#include <string>

class SdlRenderer
{
public:
    explicit SdlRenderer(const Config& config);
    ~SdlRenderer();

    SdlRenderer(const SdlRenderer&) = delete;
    SdlRenderer& operator=(const SdlRenderer&) = delete;

    bool pollQuit();
    void render(const LinkDisplayState& state);

    void showHelpOverlay();
    bool isHelpOverlayVisible() const;
    // Read-only transaction identity for diagnostics and native cache verification.
    std::uint64_t fontGeneration() const noexcept { return fontGeneration_; }

private:
    struct TextCacheEntry {
        SDL_Texture* texture = nullptr;
        TTF_Font* font = nullptr;
        std::string text;
        SDL_Color color{};
        std::uint64_t generation = 0;
        int width = 0, height = 0;
    };
    // One replaceable entry per visible role/line: status, tempo, nine help lines.
    // A changing tempo cannot accumulate historical strings/textures.
    std::array<TextCacheEntry, 11> textCache_{};
    std::uint64_t fontGeneration_ = 1;
    void invalidateTextCache() noexcept;
    void renderText(const std::string& text, TTF_Font* font, SDL_Rect area,
                    SDL_Color color, std::size_t slot, bool leftAligned = false);
    void renderBottomPhaseBar(const LinkDisplayState& state, const SDL_Rect& area, SDL_Color barColor, SDL_Color markerColor);
    void renderHelpOverlay();
    // Open all four candidate fonts; swap only if every open succeeds. On failure close temps and keep old fonts.
    bool tryReplaceFontsFromConfig(const Config& cfg);
    void applyCursorVisibilityFromConfig();

    Config config_;
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;

    TTF_Font* statusFont_ = nullptr;
    TTF_Font* tempoFont_ = nullptr;
    // Reserved for bottom text; required by four-role transactional font invariants.
    TTF_Font* bottomFont_ = nullptr;
    TTF_Font* helpFont_ = nullptr;

    bool helpOverlayVisible_ = false;
    Uint32 helpOverlayStartTime_ = 0;
};
