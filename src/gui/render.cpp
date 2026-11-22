#include "gui/render.hpp"

#include "core/membrane.hpp"

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>

namespace bassel::gui {
namespace {

constexpr float kPiF = 3.14159265358979323846f;
constexpr float kRadius = 10.0f;      // world radius of the head, matches the reference axes
constexpr float kHeightGain = 1.0f;   // vertical exaggeration of the surface
constexpr int kMaxU = 128;
constexpr int kMaxV = 64;

struct Rgb {
    float r, g, b;
};

Rgb lerp_rgb(Rgb a, Rgb b, float t)
{
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

// Diverging map matching the reference image: deep blue below the rest plane,
// white at rest, pink above.
Color diverging_colormap(float t)
{
    static const Rgb white{1.00f, 1.00f, 1.00f};
    static const Rgb cyan{0.52f, 0.72f, 0.97f};
    static const Rgb blue{0.13f, 0.30f, 0.95f};
    static const Rgb pink_light{1.00f, 0.87f, 0.95f};
    static const Rgb pink{0.95f, 0.52f, 0.80f};

    Rgb c;
    if (t < 0.0f) {
        const float a = std::clamp(-t, 0.0f, 1.0f);
        c = (a < 0.5f) ? lerp_rgb(white, cyan, a * 2.0f) : lerp_rgb(cyan, blue, (a - 0.5f) * 2.0f);
    } else {
        const float a = std::clamp(t, 0.0f, 1.0f);
        c = (a < 0.45f) ? lerp_rgb(white, pink_light, a / 0.45f)
                        : lerp_rgb(pink_light, pink, (a - 0.45f) / 0.55f);
    }
    return Color{static_cast<unsigned char>(std::lround(c.r * 255.0f)),
                 static_cast<unsigned char>(std::lround(c.g * 255.0f)),
                 static_cast<unsigned char>(std::lround(c.b * 255.0f)), 255};
}

Camera3D make_camera(const ViewState &view)
{
    const float dist = 27.0f / std::max(0.25f, view.zoom);
    Camera3D cam{};
    cam.position = Vector3{dist * std::cos(view.pitch) * std::sin(view.yaw),
                           dist * std::sin(view.pitch),
                           dist * std::cos(view.pitch) * std::cos(view.yaw)};
    cam.target = Vector3{view.pan_x, 0.0f, view.pan_y};
    cam.up = Vector3{0.0f, 1.0f, 0.0f};
    cam.fovy = 32.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

// Immediate-mode line so the wireframe and the axes box do not need their own
// mesh plumbing.
void line3(Vector3 a, Vector3 b, Color c)
{
    rlSetTexture(0);
    rlBegin(RL_LINES);
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlVertex3f(a.x, a.y, a.z);
    rlVertex3f(b.x, b.y, b.z);
    rlEnd();
}

} // namespace

MembraneRenderer::MembraneRenderer()
{
    build_geometry();
    valid_ = true;
}

MembraneRenderer::~MembraneRenderer()
{
    // Order matters. UploadMesh hands the arrays to raylib, which keeps the
    // pointers and frees them in UnloadMesh. So the mesh must be unloaded while
    // a GL context is still current, and the arrays must NOT be deleted here or
    // it is a double free.
    if (mesh_) {
        Mesh *m = static_cast<Mesh *>(mesh_);
        UnloadMesh(*m);
        // UnloadMesh frees vertices/normals/colors/indices; clear the pointers we
        // cached so nothing below touches them again.
        positions_ = nullptr;
        normals_ = nullptr;
        colors_ = nullptr;
        indices_ = nullptr;
        delete m;
        mesh_ = nullptr;
    }
    if (material_) {
        Material *mat = static_cast<Material *>(material_);
        UnloadMaterial(*mat);
        delete mat;
        material_ = nullptr;
    }
    if (target_) {
        UnloadRenderTexture(*static_cast<RenderTexture *>(target_));
        delete static_cast<RenderTexture *>(target_);
        target_ = nullptr;
    }
    delete[] heights_;
    heights_ = nullptr;
}

void MembraneRenderer::build_geometry()
{
    grid_u_ = kMaxU / 2; // 64 around
    grid_v_ = 32;        // 32 rings

    vertex_count_ = static_cast<std::uint32_t>((grid_u_ + 1) * (grid_v_ + 1));
    index_count_ = static_cast<std::uint32_t>(grid_u_ * grid_v_ * 6);

    // raylib takes ownership of these arrays on UploadMesh and frees them with
    // its own allocator, so they must come from MemAlloc, not new[]. Our own
    // scratch buffers (heights_) are plain new[] and freed by us.
    positions_ = static_cast<float *>(MemAlloc(vertex_count_ * 3 * sizeof(float)));
    normals_ = static_cast<float *>(MemAlloc(vertex_count_ * 3 * sizeof(float)));
    colors_ = static_cast<unsigned char *>(MemAlloc(vertex_count_ * 4));
    indices_ = static_cast<unsigned short *>(MemAlloc(index_count_ * sizeof(unsigned short)));
    heights_ = new float[vertex_count_]();

    std::memset(positions_, 0, vertex_count_ * 3 * sizeof(float));
    std::memset(normals_, 0, vertex_count_ * 3 * sizeof(float));

    std::uint32_t k = 0;
    for (int v = 0; v < grid_v_; ++v) {
        for (int u = 0; u < grid_u_; ++u) {
            const unsigned short i0 = static_cast<unsigned short>(v * (grid_u_ + 1) + u);
            const unsigned short i1 = static_cast<unsigned short>(i0 + 1);
            const unsigned short i2 = static_cast<unsigned short>(i0 + grid_u_ + 1);
            const unsigned short i3 = static_cast<unsigned short>(i2 + 1);
            // Counter-clockwise seen from above, so the default backface culling
            // keeps the top surface.
            indices_[k++] = i0;
            indices_[k++] = i1;
            indices_[k++] = i2;
            indices_[k++] = i1;
            indices_[k++] = i3;
            indices_[k++] = i2;
        }
    }

    // Colour the whole disc as the rest state until the first update.
    for (std::uint32_t i = 0; i < vertex_count_; ++i) {
        colors_[i * 4 + 0] = 255;
        colors_[i * 4 + 1] = 255;
        colors_[i * 4 + 2] = 255;
        colors_[i * 4 + 3] = 255;
    }
}

void MembraneRenderer::update(const core::Snapshot &snap, float dt_seconds,
                             const StickPlacement &stick)
{
    if (!positions_) return;

    const core::ModeTable &table = core::mode_table();

    blend_.update(snap.energy, dt_seconds);

    // The strike pulse is driven by the snapshot's strike counter, which the
    // renderer sees change when a note lands. It decays over ~120 ms so the
    // stick visibly jabs the head on impact instead of teleporting there.
    static std::uint32_t last_strike_count = 0;
    if (snap.strike_count != last_strike_count) {
        last_strike_count = snap.strike_count;
        strike_pulse_ = 1.0f;
    }
    strike_pulse_ = std::max(0.0f, strike_pulse_ - dt_seconds / 0.12f);

    // Normalise the display by the snapshot energy so a hard hit does not throw
    // the surface off screen, while soft hits stay visible.
    float norm = 1.0f;
    if (snap.energy > 1e-4f) norm = 1.0f / std::max(0.35f, snap.energy);

    float peak = 0.0f;

    for (int v = 0; v <= grid_v_; ++v) {
        const float rho = static_cast<float>(v) / static_cast<float>(grid_v_);
        for (int u = 0; u <= grid_u_; ++u) {
            const float phi = 2.0f * kPiF * static_cast<float>(u) / static_cast<float>(grid_u_);

            float h = 0.0f;
            for (int i = 0; i < core::kModeCount; ++i) {
                const core::Mode &md = table.modes[i];
                const float a = snap.amplitude[i];
                if (a == 0.0f) continue;
                const float radial = static_cast<float>(core::radial_shape(md.n, md.m, rho));
                const float angular =
                    (md.n == 0) ? 1.0f
                                : std::cos(static_cast<float>(md.n) * (phi - snap.strike_phi));
                h += a * radial * angular;
            }

            // The head is flat at rest: the live displacement is scaled by the
            // blend, so silence collapses the disc to a plane with no decorative
            // pattern of its own.
            const int idx = v * (grid_u_ + 1) + u;
            heights_[idx] = h * norm * blend_.live;
            peak = std::max(peak, std::fabs(heights_[idx]));

            const float r = rho * kRadius;
            positions_[idx * 3 + 0] = r * std::cos(phi);
            positions_[idx * 3 + 1] = heights_[idx] * kHeightGain;
            positions_[idx * 3 + 2] = r * std::sin(phi);
        }
    }
    last_peak_ = peak;

    // Colours from the height, mapped symmetrically about zero so both the positive
// and negative lobes are visible. A fully raised region is pink and a fully
// depressed one is blue, with white at the flat rest plane, matching the
// diverging colormap of the reference plot.
    const float colour_scale = (peak > 1e-5f) ? 1.0f / peak : 0.0f;
    for (std::uint32_t i = 0; i < vertex_count_; ++i) {
        const float t = std::clamp(heights_[i] * colour_scale, -1.0f, 1.0f);
        const Color c = diverging_colormap(t);
        colors_[i * 4 + 0] = c.r;
        colors_[i * 4 + 1] = c.g;
        colors_[i * 4 + 2] = c.b;
        colors_[i * 4 + 3] = 255;
    }

    // Normals by central differences of the height field in cylindrical
    // coordinates. Cheaper than cross products per triangle and smooth.
    for (int v = 0; v <= grid_v_; ++v) {
        const int va = (v == 0) ? 0 : v - 1;
        const int vb = (v == grid_v_) ? v : v + 1;
        const float drho = 1.0f / static_cast<float>(grid_v_);
        for (int u = 0; u <= grid_u_; ++u) {
            const int ua = (u == 0) ? grid_u_ - 1 : u - 1;
            const int ub = (u == grid_u_) ? 1 : u + 1;

            const float dh_du =
                (heights_[v * (grid_u_ + 1) + ub] - heights_[v * (grid_u_ + 1) + ua]) * 0.5f;
            const float dh_dv = (heights_[vb * (grid_u_ + 1) + u] -
                                 heights_[va * (grid_u_ + 1) + u]) * 0.5f;

            const float phi = 2.0f * kPiF * static_cast<float>(u) / static_cast<float>(grid_u_);
            const float dphi = 2.0f * kPiF / static_cast<float>(grid_u_);
            const float rho = static_cast<float>(v) / static_cast<float>(grid_v_);
            const float r = std::max(rho * kRadius, 0.02f);

            // d/du and d/dv tangents, including the height components.
            const Vector3 tu{-r * std::sin(phi) * dphi, (dh_du - (u == grid_u_ || u == 0 ? 0.0f : 0.0f)) * kHeightGain,
                             r * std::cos(phi) * dphi};
            const Vector3 tv{drho * kRadius * std::cos(phi), dh_dv * kHeightGain,
                             drho * kRadius * std::sin(phi)};

            Vector3 n = Vector3Normalize(Vector3CrossProduct(tu, tv));
            if (n.y < 0.0f) n = Vector3Negate(n);
            const int idx = v * (grid_u_ + 1) + u;
            normals_[idx * 3 + 0] = n.x;
            normals_[idx * 3 + 1] = n.y;
            normals_[idx * 3 + 2] = n.z;
        }
    }

    upload_vertices();
}

void MembraneRenderer::upload_vertices()
{
    if (!mesh_) {
        Mesh *m = new Mesh{};
        std::memset(m, 0, sizeof(Mesh));
        m->vertexCount = static_cast<int>(vertex_count_);
        m->triangleCount = static_cast<int>(index_count_ / 3);
        m->vertices = positions_;
        m->normals = normals_;
        m->colors = colors_;
        m->indices = indices_;
        mesh_ = m;

        UploadMesh(m, true); // dynamic: we rewrite the arrays every frame

        Material *mat = new Material{};
        *mat = LoadMaterialDefault();
        material_ = mat;
        uploaded_ = true;
        return;
    }

    Mesh *m = static_cast<Mesh *>(mesh_);
    // Copy the fresh arrays into the GPU buffers. UpdateMeshBuffer uploads a
    // range; uploading the whole attribute each frame is what a CPU-driven
    // surface plot costs.
    UpdateMeshBuffer(*m, 0, positions_, static_cast<int>(vertex_count_ * 3 * sizeof(float)), 0);
    UpdateMeshBuffer(*m, 1, normals_, static_cast<int>(vertex_count_ * 3 * sizeof(float)), 0);
    UpdateMeshBuffer(*m, 2, colors_, static_cast<int>(vertex_count_ * 4 * sizeof(unsigned char)), 0);
}

unsigned int MembraneRenderer::draw_to_target(int width, int height, const ViewState &view,
                                             const StickPlacement &stick)
{
    if (!mesh_ || !uploaded_) return 0;

    if (width < 8) width = 8;
    if (height < 8) height = 8;

    if (!target_ || target_w_ != width || target_h_ != height) {
        if (target_) {
            UnloadRenderTexture(*static_cast<RenderTexture *>(target_));
            delete static_cast<RenderTexture *>(target_);
            target_ = nullptr;
        }
        RenderTexture *rt = new RenderTexture{};
        *rt = LoadRenderTexture(width, height);
        if (rt->id == 0) {
            delete rt;
            return 0;
        }
        // The 3D pass is rendered into a texture and then composited. Bilinear sampling
// at the very edge pulls in the clear colour from outside the render target,
// which showed as a white halo around the disc, so the target is sampled with a
// point filter and the composite rect is inset by half a pixel.
        SetTextureFilter(rt->texture, TEXTURE_FILTER_POINT);
        target_ = rt;
        target_w_ = width;
        target_h_ = height;
    }

    RenderTexture *rt = static_cast<RenderTexture *>(target_);

    BeginTextureMode(*rt);
    ClearBackground(Color{250, 250, 252, 255});

    const Camera3D cam = make_camera(view);
    BeginMode3D(cam);

    Mesh *m = static_cast<Mesh *>(mesh_);
    Material *mat = static_cast<Material *>(material_);
    DrawMesh(*m, *mat, MatrixIdentity());

    // Wireframe: every 3rd radial ring and every 8th angular line. The reference
    // plot looks like a coarse net over a smooth surface, so the lines must be
    // far enough apart to read as structure rather than as shading.
    const Color wire{24, 24, 28, 190};
    const float lift = 0.015f;
    for (int v = 0; v <= grid_v_; v += 3) {
        for (int u = 0; u < grid_u_; ++u) {
            const int i0 = v * (grid_u_ + 1) + u;
            const int i1 = i0 + 1;
            line3(Vector3{positions_[i0 * 3], positions_[i0 * 3 + 1] + lift, positions_[i0 * 3 + 2]},
                  Vector3{positions_[i1 * 3], positions_[i1 * 3 + 1] + lift, positions_[i1 * 3 + 2]},
                  wire);
        }
    }
    // The rim must always be drawn: grid_v_ = 32 is not a multiple of 3, so the
    // stepped loop above can stop one ring short of the outer edge.
    {
        const int v = grid_v_;
        for (int u = 0; u < grid_u_; ++u) {
            const int i0 = v * (grid_u_ + 1) + u;
            const int i1 = i0 + 1;
            line3(Vector3{positions_[i0 * 3], positions_[i0 * 3 + 1] + lift, positions_[i0 * 3 + 2]},
                  Vector3{positions_[i1 * 3], positions_[i1 * 3 + 1] + lift, positions_[i1 * 3 + 2]},
                  wire);
        }
    }
    for (int u = 0; u <= grid_u_; u += 8) {
        for (int v = 0; v < grid_v_; ++v) {
            const int i0 = v * (grid_u_ + 1) + u;
            const int i1 = i0 + grid_u_ + 1;
            line3(Vector3{positions_[i0 * 3], positions_[i0 * 3 + 1] + lift, positions_[i0 * 3 + 2]},
                  Vector3{positions_[i1 * 3], positions_[i1 * 3 + 1] + lift, positions_[i1 * 3 + 2]},
                  wire);
        }
    }

    draw_stick(view, stick);
    draw_axes(view, kRadius);
    EndMode3D();
    EndTextureMode();

    return rt->texture.id;
}

// Draws the beater: a tapered shaft whose tip sits at the strike point on the
// head, angled by the tilt parameter. The stick's contact point is derived from
// the same radius and azimuth the synth uses, so what you see is where the head
// was actually hit.
void MembraneRenderer::draw_stick(const ViewState &view, const StickPlacement &stick)
{
    const float angle = stick.azimuth_deg * (kPiF / 180.0f);
    const float rho = std::clamp(stick.radius, 0.0f, 1.0f);
    const float tip_r = rho * kRadius;

    // The head surface height at the strike point, so the tip meets the skin
    // rather than floating above or sinking through it.
    const int u_idx = static_cast<int>((angle / (2.0f * kPiF)) * grid_u_ + 0.5f) % grid_u_;
    const int v_idx = std::clamp(static_cast<int>(rho * grid_v_ + 0.5f), 0, grid_v_);
    const int idx = v_idx * (grid_u_ + 1) + u_idx;
    const float surface_y = positions_[idx * 3 + 1];

    const Vector3 tip{tip_r * std::cos(angle), surface_y, tip_r * std::sin(angle)};

    // Raised position: the stick lifts along the head's normal direction. Height
    // 0 rests the tip on the skin, 1 lifts it clear. The total reach is kept
    // under the axes box height so the stick stays inside the viewport.
    const float hover = stick.height * 2.4f;

    // On impact the stick jabs downward, which is what the strike pulse is for.
    const float jab = strike_pulse_ * 0.40f;
    const float lift = std::max(0.0f, hover - jab);

    // Shaft direction: up from the tip, leaning by the tilt. The tilt rotates
    // the shaft away from vertical in the azimuthal plane, which reads as the
    // drummer holding the stick at an angle from outside the head.
    const float tilt = stick.tilt_deg * (kPiF / 180.0f);
    const float shaft_len = 4.6f;
    const Vector3 lean{std::sin(tilt) * std::cos(angle), std::cos(tilt),
                       std::sin(tilt) * std::sin(angle)};

    const Vector3 base{tip.x, tip.y + lift, tip.z};
    const Vector3 top{base.x + lean.x * shaft_len, base.y + lean.y * shaft_len,
                      base.z + lean.z * shaft_len};

    // Shaft: a thin cylinder with a slightly bulbous head at the tip, which is
    // what a timpani mallet looks like. Draw the head first so the shaft joins it.
    const Color shaft_col{196, 150, 104, 255};
    const Color head_col{242, 236, 226, 255};
    const Color shadow_col{150, 156, 170, 140};

    // Contact marker on the head, so the strike point is unambiguous even when
    // the stick is raised high.
    DrawCylinderEx(Vector3{tip.x, tip.y + 0.01f, tip.z}, Vector3{tip.x, tip.y + 0.02f, tip.z}, 0.32f,
                   0.32f, 20, shadow_col);

    DrawCylinderEx(base, top, 0.16f, 0.10f, 12, shaft_col);

    // Mallet head at the contact end.
    DrawSphereEx(Vector3{base.x, base.y + 0.26f, base.z}, 0.46f, 12, 16, head_col);

    // A short highlight down the shaft sells the cylindrical shading without a
    // custom shader.
    const Vector3 a{base.x + lean.z * 0.07f, base.y + 0.4f, base.z - lean.x * 0.07f};
    const Vector3 b{top.x + lean.z * 0.05f, top.y - 0.1f, top.z - lean.x * 0.05f};
    line3(a, b, Color{255, 246, 232, 120});

    (void)view;
}

void MembraneRenderer::draw_axes(const ViewState &view, float radius)
{
    (void)view;
    const Color box{90, 90, 90, 200};
    const float h = 6.0f;
    const float r = radius;

    // The MATLAB-style back walls: a floor square plus a vertical box, open
    // toward the camera.
    const Vector3 corners[4] = {
        {-r, -h, -r}, {r, -h, -r}, {r, -h, r}, {-r, -h, r},
    };
    for (int i = 0; i < 4; ++i) line3(corners[i], corners[(i + 1) % 4], box);
    for (int i = 0; i < 4; ++i) line3(corners[i], Vector3{corners[i].x, h, corners[i].z}, box);

    // Ticks along the two ground axes, spaced like the 10 / 0 / -10 in the
    // reference image.
    for (int i = -1; i <= 1; ++i) {
        const float x = static_cast<float>(i) * r * 0.6f;
        line3(Vector3{x, -h, -r}, Vector3{x, -h, -r + 0.5f}, box);
        line3(Vector3{x, -h, r}, Vector3{x, -h, r - 0.5f}, box);
        line3(Vector3{-r, -h, x}, Vector3{-r + 0.5f, -h, x}, box);
        line3(Vector3{r, -h, x}, Vector3{r - 0.5f, -h, x}, box);
    }
    // Vertical ticks on the back corner.
    for (int i = -1; i <= 1; ++i) {
        const float y = static_cast<float>(i) * h * 0.55f;
        line3(Vector3{-r, y, -r}, Vector3{-r + 0.4f, y, -r}, box);
        line3(Vector3{r, y, -r}, Vector3{r - 0.4f, y, -r}, box);
    }
}

} // namespace bassel::gui