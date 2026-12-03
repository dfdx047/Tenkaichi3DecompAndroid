// Offline pictures of the Tag Team's Dragon Radar, drawn by the game's own port/src/gs/tag_radar.h with Dear ImGui
// and a small software rasterizer. The fight is staged (tagradar::staged); only the radar is the game's.
//   g++ -O2 -Iport/third_party/imgui -Iport/include port/tests/tagradar/preview.cpp port/third_party/imgui/imgui{,_draw,_tables,_widgets}.cpp -o /tmp/radar
//   /tmp/radar <font.ttf> <outdir> <frames> [width height]      writes outdir/f000.ppm ...
#include <cstdlib>
#include <vector>
#include <string>
#include "imgui.h"
#include "../../src/gs/tag_radar.h"

static int W = 1200, H = 540;
static std::vector<float> fb;

static void raster(const ImDrawVert *v, const ImDrawIdx *idx, unsigned count, ImTextureData *tex, ImVec4 clip) {
    for (unsigned n = 0; n + 2 < count; n += 3) {
        const ImDrawVert &a = v[idx[n]], &b = v[idx[n + 1]], &c = v[idx[n + 2]];
        float den = (b.pos.y - c.pos.y) * (a.pos.x - c.pos.x) + (c.pos.x - b.pos.x) * (a.pos.y - c.pos.y);
        if (std::fabs(den) < 1e-9f) continue;
        int x0 = std::max((int)std::floor(std::min({a.pos.x, b.pos.x, c.pos.x})), std::max(0, (int)clip.x));
        int x1 = std::min((int)std::ceil(std::max({a.pos.x, b.pos.x, c.pos.x})), std::min(W, (int)clip.z));
        int y0 = std::max((int)std::floor(std::min({a.pos.y, b.pos.y, c.pos.y})), std::max(0, (int)clip.y));
        int y1 = std::min((int)std::ceil(std::max({a.pos.y, b.pos.y, c.pos.y})), std::min(H, (int)clip.w));
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float l0 = ((b.pos.y - c.pos.y) * (px - c.pos.x) + (c.pos.x - b.pos.x) * (py - c.pos.y)) / den;
            float l1 = ((c.pos.y - a.pos.y) * (px - c.pos.x) + (a.pos.x - c.pos.x) * (py - c.pos.y)) / den;
            float l2 = 1 - l0 - l1;
            if (l0 < -1e-5f || l1 < -1e-5f || l2 < -1e-5f) continue;
            float col[4];
            for (int k = 0; k < 4; k++)
                col[k] = (l0 * ((a.col >> (8 * k)) & 255) + l1 * ((b.col >> (8 * k)) & 255) + l2 * ((c.col >> (8 * k)) & 255)) / 255.0f;
            if (tex) {
                float u = l0 * a.uv.x + l1 * b.uv.x + l2 * c.uv.x, w = l0 * a.uv.y + l1 * b.uv.y + l2 * c.uv.y;
                int tx = std::clamp((int)(u * tex->Width), 0, tex->Width - 1), ty = std::clamp((int)(w * tex->Height), 0, tex->Height - 1);
                const unsigned char *t = (const unsigned char *)tex->GetPixelsAt(tx, ty);
                if (tex->BytesPerPixel == 4) for (int k = 0; k < 4; k++) col[k] *= t[k] / 255.0f;
                else col[3] *= t[0] / 255.0f;
            }
            float *o = &fb[(y * W + x) * 3];
            for (int k = 0; k < 3; k++) o[k] = o[k] * (1 - col[3]) + col[k] * col[3];
        }
    }
}

int main(int argc, char **argv) {
    if (argc < 4) return 2;
    int frames = atoi(argv[3]);
    if (argc > 5) { W = atoi(argv[4]); H = atoi(argv[5]); }
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr; io.DisplaySize = ImVec2((float)W, (float)H);
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.Fonts->AddFontFromFileTTF(argv[1], 20.0f);
    static tagradar::State state;
    static TagHudState s;
    for (int f = 0; f < frames; f++) {
        float seconds = 1.0f + f / 15.0f;
        for (int step = 1; step >= 0; step--) { /* (the game's 30 ticks, drawn at 15 pictures: both are followed) */
            tagradar::staged(s, seconds - step / 30.0f);
            for (int i = 0; i < s.count; i++) tagradar::follow(state.track[i], s.actors[i], s.frame);
        }
        if (f == 0) for (int k = 0; k < 40; k++) state.range += (300.0f - state.range) * 0.14f;
        io.DeltaTime = 1.0f / 15;
        ImGui::NewFrame();
        ImDrawList *d = ImGui::GetBackgroundDrawList();
        tagradar::Layout at = tagradar::layout(ImVec2(0, 0), ImVec2((float)W, (float)H), H / 448.0f, 100, 0);
        tagradar::draw(d, state, s, s.view[0], at, (unsigned long long)(seconds * 1000), 2, true);
        ImGui::Render();
        fb.assign((size_t)W * H * 3, 0);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            float t = (float)y / H, *o = &fb[(y * W + x) * 3];
            bool ground = t > 0.52f;
            o[0] = ground ? 0.46f - 0.2f * t : 0.35f + 0.3f * t; o[1] = ground ? 0.38f - 0.16f * t : 0.58f + 0.25f * t; o[2] = ground ? 0.24f - 0.1f * t : 0.88f;
        }
        ImDrawData *dd = ImGui::GetDrawData();
        if (dd->Textures) for (ImTextureData *t : *dd->Textures) if (t->Status != ImTextureStatus_OK) { t->SetTexID((ImTextureID)1); t->SetStatus(ImTextureStatus_OK); }
        for (ImDrawList *l : dd->CmdLists) for (const ImDrawCmd &cmd : l->CmdBuffer)
            raster(l->VtxBuffer.Data + cmd.VtxOffset, l->IdxBuffer.Data + cmd.IdxOffset, cmd.ElemCount, cmd.TexRef._TexData, cmd.ClipRect);
        char name[512];
        snprintf(name, sizeof(name), "%s/f%03d.ppm", argv[2], f);
        FILE *out = fopen(name, "wb");
        if (!out) return 1;
        fprintf(out, "P6\n%d %d\n255\n", W, H);
        for (float v : fb) fputc((int)(std::clamp(v, 0.0f, 1.0f) * 255), out);
        fclose(out);
    }
    return 0;
}
