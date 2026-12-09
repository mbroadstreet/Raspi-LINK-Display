// Native SDL/TTF cache verification. GNU --wrap observes real resources, never fake handles.
#include "SdlRenderer.h"
#include "DisplayText.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>

namespace fs = std::filesystem;
namespace {
struct Font { int id; std::string path; int size; };
struct Use { int font; std::string text; SDL_Color color; };
struct Texture { int id; Use use; };
std::map<TTF_Font*, Font> fonts;
std::map<SDL_Surface*, Use> surfaces;
std::map<SDL_Texture*, Texture> textures;
std::vector<Use> draws;
int fontId=0, textureId=0, opens=0, closes=0, rasters=0, creates=0, destroys=0;
int checks=0, failures=0, failOpen=0;
bool failRaster=false, failTexture=false;
SdlRenderer* probe=nullptr;
std::set<int> oldFonts;
std::uint64_t expectedGeneration=0;
int closeProbes=0;
const std::string fontPath="/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
void must(bool ok,const char* message) { if (!ok) throw std::runtime_error(message); }
void check(const std::string& name,bool ok) {
    ++checks; if (!ok) ++failures;
    std::cout << (ok ? "PASS " : "FAIL ") << name << '\n';
}
bool sameColor(SDL_Color a,SDL_Color b) { return a.r==b.r && a.g==b.g && a.b==b.b && a.a==b.a; }
bool fontLive(int id) {
    for (const auto& f:fonts) if (f.second.id==id) return true;
    return false;
}
std::set<int> textureIds() {
    std::set<int> result; for (const auto& t:textures) result.insert(t.second.id); return result;
}
std::set<int> fontIds() {
    std::set<int> result; for (const auto& f:fonts) result.insert(f.second.id); return result;
}
bool hasDraw(const std::string& text,SDL_Color color) {
    for (const auto& use:draws) if (use.text==text && sameColor(use.color,color)) return true;
    return false;
}
void key(SdlRenderer& renderer,SDL_Keycode code) {
    SDL_Event event{}; event.type=SDL_KEYDOWN; event.key.keysym.sym=code;
    must(SDL_PushEvent(&event)==1,"Native event enqueue failed");
    must(!renderer.pollQuit(),"Non-quit native event unexpectedly quit");
}
void frame(SdlRenderer& renderer,const LinkDisplayState& state) { draws.clear(); renderer.render(state); }
struct Fixture {
    fs::path directory;
    Fixture() {
        auto nonce=std::chrono::steady_clock::now().time_since_epoch().count();
        for (int i=0;i<100;++i) {
            auto path=fs::temp_directory_path()/("link-cache-"+std::to_string(nonce)+"-"+std::to_string(i));
            if (fs::create_directory(path)) { directory=path; break; }
        }
        must(!directory.empty(),"Exclusive cache fixture unavailable");
    }
    ~Fixture() { fs::remove_all(directory); }
    void write(int size=31) {
        std::ofstream out(directory/"runtime.conf");
        out << "font_path=" << fontPath << "\nstatus_font_size=" << size
            << "\ntempo_font_size=82\nbottom_font_size=21\nhelp_font_size=18\nhelp_overlay_seconds=60\n"
            << "color_presets=default,alt,alpha,help\ncolor_preset=default\ncolor_preset.default.name=Default\ncolor_preset.alt.name=Alternate\n"
            << "color_preset.alt.tempo_color=1,2,3,128\ncolor_preset.alt.status_connected_color=11,12,13,100\n"
            << "color_preset.alpha.name=Alpha only\ncolor_preset.alpha.tempo_color=1,2,3,127\n"
            << "color_preset.alpha.status_connected_color=11,12,13,99\n"
            << "color_preset.help.name=Help only\ncolor_preset.help.tempo_color=1,2,3,127\n"
            << "color_preset.help.status_connected_color=11,12,13,99\ncolor_preset.help.help_overlay_text_color=20,30,40,200\n";
        out.close(); must(static_cast<bool>(out),"Cannot write cache fixture");
    }
    Config config() {
        std::vector<std::string> args={"cache-test","--config",(directory/"runtime.conf").string(),"--windowed"};
        std::vector<char*> argv; for (auto& arg:args) argv.push_back(arg.data());
        return parseConfig(static_cast<int>(argv.size()),argv.data());
    }
};
}

extern "C" {
TTF_Font* __real_TTF_OpenFont(const char*,int);
void __real_TTF_CloseFont(TTF_Font*);
SDL_Surface* __real_TTF_RenderUTF8_Blended(TTF_Font*,const char*,SDL_Color);
SDL_Texture* __real_SDL_CreateTextureFromSurface(SDL_Renderer*,SDL_Surface*);
int __real_SDL_RenderCopy(SDL_Renderer*,SDL_Texture*,const SDL_Rect*,const SDL_Rect*);
void __real_SDL_DestroyTexture(SDL_Texture*);
void __real_SDL_FreeSurface(SDL_Surface*);
void __real_SDL_DestroyRenderer(SDL_Renderer*);
TTF_Font* __wrap_TTF_OpenFont(const char* path,int size) {
    ++opens;
    if (failOpen==opens) { SDL_SetError("cache fixture font-open failure"); return nullptr; }
    auto* font=__real_TTF_OpenFont(path,size);
    if (font) { must(!fonts.count(font),"Duplicate live font"); fonts.emplace(font,Font{++fontId,path,size}); }
    return font;
}
void __wrap_TTF_CloseFont(TTF_Font* font) {
    must(fonts.count(font),"Unknown/double font close");
    const int id=fonts.at(font).id;
    // No texture may outlive its owning font, including during staged rollback.
    for (const auto& t:textures) must(t.second.use.font!=id,"Texture survived owning font close");
    if (probe && oldFonts.count(id)) {
        must(probe->fontGeneration()==expectedGeneration,"Generation not published before old-font close");
        for (const auto& t:textures) must(!oldFonts.count(t.second.use.font),"Old cache not invalidated before font close");
        frame(*probe,LinkDisplayState{});
        must(draws.size()==11,"Reentrant close-probe did not draw all cached roles");
        for (const auto& d:draws) must(!oldFonts.count(d.font) && fontLive(d.font),"Reentrant close-probe drew stale font");
        ++closeProbes;
    }
    fonts.erase(font); ++closes; __real_TTF_CloseFont(font);
}
SDL_Surface* __wrap_TTF_RenderUTF8_Blended(TTF_Font* font,const char* text,SDL_Color color) {
    must(fonts.count(font),"Raster used closed font"); ++rasters;
    if (failRaster) { failRaster=false; SDL_SetError("cache fixture raster failure"); return nullptr; }
    auto* surface=__real_TTF_RenderUTF8_Blended(font,text,color);
    if (surface) { must(!surfaces.count(surface),"Duplicate live surface"); surfaces.emplace(surface,Use{fonts.at(font).id,text,color}); }
    return surface;
}
SDL_Texture* __wrap_SDL_CreateTextureFromSurface(SDL_Renderer* renderer,SDL_Surface* surface) {
    must(surfaces.count(surface),"Texture missing native raster provenance");
    if (failTexture) { failTexture=false; SDL_SetError("cache fixture texture failure"); return nullptr; }
    auto* texture=__real_SDL_CreateTextureFromSurface(renderer,surface);
    if (texture) { must(!textures.count(texture),"Duplicate live texture"); textures.emplace(texture,Texture{++textureId,surfaces.at(surface)}); ++creates; }
    return texture;
}
int __wrap_SDL_RenderCopy(SDL_Renderer* renderer,SDL_Texture* texture,const SDL_Rect* src,const SDL_Rect* dst) {
    must(textures.count(texture),"Draw used untracked/destroyed texture");
    auto use=textures.at(texture).use;
    must(fontLive(use.font),"Draw used closed font provenance");
    int result=__real_SDL_RenderCopy(renderer,texture,src,dst);
    must(result==0,"Real texture draw failed"); draws.push_back(use); return result;
}
void __wrap_SDL_DestroyTexture(SDL_Texture* texture) {
    must(textures.erase(texture)==1,"Unknown/double texture destruction"); ++destroys;
    __real_SDL_DestroyTexture(texture);
}
void __wrap_SDL_FreeSurface(SDL_Surface* surface) {
    must(surfaces.erase(surface)==1,"Unknown/double surface free"); __real_SDL_FreeSurface(surface);
}
void __wrap_SDL_DestroyRenderer(SDL_Renderer* renderer) {
    must(textures.empty() && surfaces.empty(),"Native resources not cleared before renderer destruction");
    __real_SDL_DestroyRenderer(renderer);
}
}

int main() {
    try {
        Fixture fixture; fixture.write();
        auto config=fixture.config();
        {
            SdlRenderer renderer(config);
            const auto initial=renderer.fontGeneration();
            check("initial_font_generation",initial==1);
            renderer.showHelpOverlay();
            LinkDisplayState state;
            frame(renderer,state);
            check("one_entry_per_visible_role_line",textures.size()==11 && draws.size()==11 && surfaces.empty());
            const int tempoFont=draws[1].font;
            auto ids=textureIds(); int r=rasters,c=creates,d=destroys;
            for (int i=0;i<30;++i) frame(renderer,state);
            check("unchanged_frames_zero_raster_and_texture_creation",rasters==r && creates==c && destroys==d && textureIds()==ids && draws.size()==11);
            std::set<int> drawFonts; for (const auto& draw:draws) drawFonts.insert(draw.font);
            check("role_font_isolation",drawFonts.size()==3 && fonts.size()==4);

            state.tempoBpm=121.25; frame(renderer,state);
            check("tempo_targeted_replace",rasters==r+1 && creates==c+1 && destroys==d+1 && textures.size()==11 && hasDraw(DisplayText::formatTempoLine(state),{84,89,166,255}));
            r=rasters;c=creates;d=destroys;
            state.linkEnabled=true; state.remotePeers=0; frame(renderer,state);
            check("status_no_peers_targeted_replace",rasters==r+1 && creates==c+1 && destroys==d+1 && hasDraw(DisplayText::formatStatusLine(state),{40,54,88,255}));
            r=rasters;c=creates;d=destroys;
            state.remotePeers=2; frame(renderer,state);
            check("status_connected_targeted_replace",rasters==r+1 && creates==c+1 && destroys==d+1 && hasDraw(DisplayText::formatStatusLine(state),{105,105,95,255}));
            r=rasters;c=creates;d=destroys;
            key(renderer,SDLK_p); frame(renderer,state);
            check("palette_targeted_status_and_tempo_replace",rasters==r+2 && creates==c+2 && destroys==d+2 && hasDraw(DisplayText::formatStatusLine(state),{11,12,13,100}) && hasDraw(DisplayText::formatTempoLine(state),{1,2,3,128}));
            r=rasters;c=creates;d=destroys;
            frame(renderer,state);
            check("palette_unchanged_frame_reuses",rasters==r && creates==c && destroys==d);
            key(renderer,SDLK_p); frame(renderer,state);
            check("alpha_only_key_change_replaces_two_entries",rasters==r+2 && creates==c+2 && destroys==d+2 && hasDraw(DisplayText::formatStatusLine(state),{11,12,13,99}) && hasDraw(DisplayText::formatTempoLine(state),{1,2,3,127}));
            r=rasters;c=creates;d=destroys;
            key(renderer,SDLK_p); frame(renderer,state);
            check("help_palette_replaces_only_nine_help_lines",rasters==r+9 && creates==c+9 && destroys==d+9 && hasDraw("F1 Help",{20,30,40,200}));
            for (int i=0;i<150;++i) { state.tempoBpm=130+i; frame(renderer,state); }
            check("tempo_history_bounded",textures.size()==11 && creates-destroys==11);

            // Failed new keys are not drawn as old text; old ownership survives for retry.
            ids=textureIds(); state.tempoBpm=333.25; r=rasters;c=creates;d=destroys; failRaster=true;
            frame(renderer,state);
            bool tempoDrawn=false; for (const auto& draw:draws) if (draw.font==tempoFont) tempoDrawn=true;
            check("raster_failure_preserves_cache_without_stale_draw",rasters==r+1 && creates==c && destroys==d && textureIds()==ids && draws.size()==10 && !tempoDrawn && surfaces.empty());
            frame(renderer,state);
            check("raster_failure_retries_real_creation",creates==c+1 && destroys==d+1 && draws.size()==11);
            ids=textureIds(); state.tempoBpm=334.25; r=rasters;c=creates;d=destroys;failTexture=true;
            frame(renderer,state);
            check("texture_creation_failure_frees_surface_and_preserves_cache",rasters==r+1 && creates==c && destroys==d && textureIds()==ids && draws.size()==10 && surfaces.empty());
            frame(renderer,state);
            check("texture_creation_failure_retries",creates==c+1 && destroys==d+1 && draws.size()==11);

            for (int boundary=1;boundary<=4;++boundary) {
                ids=textureIds(); const auto live=fontIds(); const auto generation=renderer.fontGeneration();
                c=creates;d=destroys;r=rasters;
                fixture.write(35+boundary); failOpen=opens+boundary;
                key(renderer,SDLK_r); failOpen=0;
                check("font_failure_rollback_"+std::to_string(boundary),renderer.fontGeneration()==generation && textureIds()==ids && fontIds()==live && creates==c && destroys==d);
                frame(renderer,state);
                check("font_failure_cache_reuse_"+std::to_string(boundary),rasters==r && creates==c && destroys==d && draws.size()==11 && surfaces.empty());
            }
            fixture.write(40); oldFonts=fontIds(); probe=&renderer; expectedGeneration=initial+1;
            d=destroys; c=creates; closeProbes=0;
            key(renderer,SDLK_r); probe=nullptr;
            check("successful_font_swap_generation_increment",renderer.fontGeneration()==initial+1 && closeProbes==4);
            check("success_invalidates_all_old_entries_before_close_probe",destroys==d+11 && creates==c+11 && textures.size()==11);
            state=LinkDisplayState{};r=rasters;c=creates;d=destroys;
            frame(renderer,state);
            check("close_probe_cached_new_generation_reused",rasters==r && creates==c && destroys==d && draws.size()==11);
            const auto newFonts=fontIds();
            bool allNew=true; for (const auto& draw:draws) allNew=allNew && newFonts.count(draw.font) && !oldFonts.count(draw.font);
            check("all_draws_use_live_new_font_metadata",allNew && newFonts.size()==4);
        }
        check("all_textures_destroyed_before_renderer",textures.empty() && creates==destroys);
        check("all_surfaces_freed",surfaces.empty());
        check("all_opened_fonts_closed",fonts.empty() && closes==fontId);
        std::cout << "Cache checks=" << checks << " failures=" << failures << " textures_created=" << creates << " textures_destroyed=" << destroys << '\n';
        return failures ? 1 : 0;
    } catch (const std::exception& e) {
        std::cerr << "CACHE HARNESS ERROR: " << e.what() << '\n'; return 2;
    }
}
