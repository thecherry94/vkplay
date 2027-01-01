#include "base/ui_on_cpu.h"

#include "base/share_work.h"
#include "base/ui.h"

#include <algorithm>
#include <cmath>

namespace {

struct Layer {                                          // premultiplied, 0 to 1
    int w = 0, h = 0;
    std::vector<glm::vec4> at;
};

void blur(std::vector<glm::vec4>& a, int w, int h, int r)
{
    if (r < 1) return;
    std::vector<glm::vec4> b(a.size());
    for (int turn = 0; turn < 3; ++turn) {                 // three boxes after each other are nearly a bell
        for (int y = 0; y < h; ++y) {
            glm::vec4 sum(0);
            const auto line = [&](int x) -> const glm::vec4& { return a[static_cast<size_t>(y) * w + std::clamp(x, 0, w - 1)]; };
            for (int x = -r; x <= r; ++x) sum += line(x);
            for (int x = 0; x < w; ++x) b[static_cast<size_t>(y) * w + x] = sum / static_cast<float>(2 * r + 1), sum += line(x + r + 1) - line(x - r);
        }
        for (int x = 0; x < w; ++x) {
            glm::vec4 sum(0);
            const auto line = [&](int y) -> const glm::vec4& { return b[static_cast<size_t>(std::clamp(y, 0, h - 1)) * w + x]; };
            for (int y = -r; y <= r; ++y) sum += line(y);
            for (int y = 0; y < h; ++y) a[static_cast<size_t>(y) * w + x] = sum / static_cast<float>(2 * r + 1), sum += line(y + r + 1) - line(y - r);
        }
    }
}

glm::vec4 colour_of(ImU32 c) { return glm::vec4(c & 255, c >> 8 & 255, c >> 16 & 255, c >> 24) / 255.0f; }

struct Texture { const uint8_t* at = nullptr; int w = 0, h = 0, bytes = 4; };
glm::vec4 read(const Texture& t, glm::vec2 uv)
{
    if (!t.at) return glm::vec4(1);
    const glm::vec2 p = uv * glm::vec2(t.w, t.h) - 0.5f, f = glm::floor(p), s = p - f;
    const auto one = [&](int x, int y) {
        const uint8_t* q = t.at + (static_cast<size_t>(std::clamp(y, 0, t.h - 1)) * t.w + std::clamp(x, 0, t.w - 1)) * t.bytes;
        return t.bytes == 1 ? glm::vec4(1, 1, 1, q[0] / 255.0f) : glm::vec4(q[0], q[1], q[2], q[3]) / 255.0f;
    };
    const int x = static_cast<int>(f.x), y = static_cast<int>(f.y);
    return glm::mix(glm::mix(one(x, y), one(x + 1, y), s.x), glm::mix(one(x, y + 1), one(x + 1, y + 1), s.x), s.y);
}

void triangle(Layer& out, const ImDrawVert& a, const ImDrawVert& b, const ImDrawVert& c, const Texture& t, glm::ivec4 clip)
{
    const auto v = [](ImVec2 p) { return glm::vec2(p.x, p.y); };
    const glm::vec2 p = v(a.pos), q = v(b.pos), r = v(c.pos);
    const float area = (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
    if (std::abs(area) < 1e-9f) return;
    const int x0 = std::max(clip.x, static_cast<int>(std::floor(std::min({p.x, q.x, r.x}) - 0.5f))), x1 = std::min(clip.z, static_cast<int>(std::ceil(std::max({p.x, q.x, r.x}) + 0.5f)));
    const int y0 = std::max(clip.y, static_cast<int>(std::floor(std::min({p.y, q.y, r.y}) - 0.5f))), y1 = std::min(clip.w, static_cast<int>(std::ceil(std::max({p.y, q.y, r.y}) + 0.5f)));
    const glm::vec4 ca = colour_of(a.col), cb = colour_of(b.col), cc = colour_of(c.col);
    const float sign = area > 0 ? 1.0f : -1.0f;
    // An edge belongs to one of the two triangles that share it: left and upper ones, as the card has it.
    const auto mine = [&](glm::vec2 from, glm::vec2 to) { const glm::vec2 d = (to - from) * sign; return d.y < 0 || (d.y == 0 && d.x > 0); };
    const bool ma = mine(q, r), mb = mine(r, p), mc = mine(p, q);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const glm::vec2 m = {static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f};
            const float wa = ((q.x - m.x) * (r.y - m.y) - (q.y - m.y) * (r.x - m.x)) / area, wb = ((r.x - m.x) * (p.y - m.y) - (r.y - m.y) * (p.x - m.x)) / area, wc = 1 - wa - wb;
            if (wa < 0 || wb < 0 || wc < 0 || (wa == 0 && !ma) || (wb == 0 && !mb) || (wc == 0 && !mc)) continue;
            const glm::vec4 is = (ca * wa + cb * wb + cc * wc) * read(t, v(a.uv) * wa + v(b.uv) * wb + v(c.uv) * wc);
            glm::vec4& over = out.at[static_cast<size_t>(y) * out.w + x];
            over = glm::vec4(glm::vec3(is) * is.a, is.a) + over * (1 - is.a);
        }
    }
}

}   // namespace

void ui_on_cpu_begin(glm::vec2 size, const std::filesystem::path& fonts)
{
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = io.LogFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    io.DisplaySize = {size.x, size.y};
    io.DeltaTime = 1.0f / 60;
    io.Fonts->AddFontDefault();
    ui_faces_load(fonts);
}

void ui_on_cpu_draw(const UiOnCpu& ui, CpuPicture& picture)
{
    const ImDrawData& data = *ImGui::GetDrawData();
    ImTextureID next = 1;
    if (data.Textures) {
        for (ImTextureData* t : *data.Textures) {
            if (t->Status == ImTextureStatus_WantDestroy) { t->SetTexID(ImTextureID_Invalid), t->SetStatus(ImTextureStatus_Destroyed); continue; }
            if (t->TexID == ImTextureID_Invalid) t->SetTexID(next);
            next = std::max(next, t->TexID) + 1;
            t->SetStatus(ImTextureStatus_OK);
        }
    }
    Layer layer{picture.width, picture.height, std::vector<glm::vec4>(static_cast<size_t>(picture.width) * picture.height, glm::vec4(0))};
    for (const ImDrawList* list : data.CmdLists) {
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            Texture t;
            if (const auto own = ui.pictures.find(cmd.GetTexID()); own != ui.pictures.end()) t = {own->second->rgba.data(), own->second->width, own->second->height, 4};
            else if (data.Textures) for (const ImTextureData* has : *data.Textures) if (has->TexID == cmd.GetTexID()) t = {has->Pixels, has->Width, has->Height, has->BytesPerPixel};
            const glm::ivec4 clip = {std::max(0, static_cast<int>(cmd.ClipRect.x)), std::max(0, static_cast<int>(cmd.ClipRect.y)), std::min(layer.w, static_cast<int>(cmd.ClipRect.z)), std::min(layer.h, static_cast<int>(cmd.ClipRect.w))};
            for (unsigned i = 0; i + 2 < cmd.ElemCount; i += 3) {
                const auto corner = [&](unsigned k) -> const ImDrawVert& { return list->VtxBuffer[static_cast<int>(cmd.VtxOffset + list->IdxBuffer[static_cast<int>(cmd.IdxOffset + i + k)])]; };
                triangle(layer, corner(0), corner(1), corner(2), t, clip);
            }
        }
    }
    std::vector<glm::vec4> near_, wide;
    if (ui.glow > 0) {
        const float unit = static_cast<float>(picture.height) / 1440;
        near_ = wide = layer.at;
        blur(near_, layer.w, layer.h, static_cast<int>(std::lround(4 * unit))), blur(wide, layer.w, layer.h, static_cast<int>(std::lround(14 * unit)));
    }
    for (size_t i = 0; i < layer.at.size(); ++i) {
        uint8_t* p = picture.rgba.data() + 4 * i;
        glm::vec3 c = glm::vec3(layer.at[i]) + glm::vec3(p[0], p[1], p[2]) / 255.0f * (1 - layer.at[i].a);
        if (ui.glow > 0) {                                      // not where all around is bright already: black words on a white row stay black
            const glm::vec3 n = glm::vec3(near_[i]), g = ui.glow * (0.55f * n + 0.45f * glm::vec3(wide[i]));
            const float full = std::clamp(1 - 1.6f * std::max({n.x, n.y, n.z}), 0.0f, 1.0f) * (1 - glm::smoothstep(0.4f, 0.55f, std::max({wide[i].x, wide[i].y, wide[i].z})));       // as ui_light.slang
            c += g * full * (1.0f - glm::clamp(c, 0.0f, 1.0f));
        }
        for (int k = 0; k < 3; ++k) p[k] = static_cast<uint8_t>(std::clamp(c[k], 0.0f, 1.0f) * 255 + 0.5f);
        p[3] = 255;
    }
}

CpuPicture out_of_focus(const CpuPicture& picture, float radius)
{
    std::vector<glm::vec4> a(picture.rgba.size() / 4);
    for (size_t i = 0; i < a.size(); ++i) a[i] = glm::vec4(picture.rgba[4 * i], picture.rgba[4 * i + 1], picture.rgba[4 * i + 2], 255) / 255.0f;
    blur(a, picture.width, picture.height, static_cast<int>(std::lround(radius * 0.58f)));
    CpuPicture out = picture;
    for (size_t i = 0; i < a.size(); ++i) for (int k = 0; k < 4; ++k) out.rgba[4 * i + k] = static_cast<uint8_t>(std::clamp(a[i][k], 0.0f, 1.0f) * 255 + 0.5f);
    return out;
}
