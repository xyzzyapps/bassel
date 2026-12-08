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

void MembraneRenderer::release_gpu()
{
    if (released_) return;
    released_ = true;

    // Order matters. UploadMesh hands the arrays to raylib, which keeps the
    // pointers and frees them in UnloadMesh, so the arrays must NOT be deleted
    // here or it is a double free.
    if (mesh_) {
        Mesh *m = static_cast<Mesh *>(mesh_);
        UnloadMesh(*m);
        positions_ = nullptr;
        normals_ = nullptr;
        colors_ = nullptr;
        indices_ = nullptr;
        delete m;
        mesh_ = nullptr;
    }
    if (material_) {
        // Same trap as PropShader: the material came from LoadMaterialDefault,
        // so UnloadMaterial would free raylib's shared default texture. Only the
        // CPU-side struct is ours to delete.
        delete static_cast<Material *>(material_);
        material_ = nullptr;
    }
    if (target_) {
        UnloadRenderTexture(*static_cast<RenderTexture *>(target_));
        delete static_cast<RenderTexture *>(target_);
        target_ = nullptr;
    }
    prop_shader_.destroy();
    uploaded_ = false;
}

MembraneRenderer::~MembraneRenderer()
{
    // If the owner did not call release_gpu() while the context was current we
    // must not try to unload anything now: the context is gone and touching it
    // corrupts the heap. Only plain CPU memory is freed here.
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
    if (snap.strike_count != last_strike_count_) {
        last_strike_count_ = snap.strike_count;
        strike_pulse_ = 1.0f;
    }
    strike_pulse_ = std::max(0.0f, strike_pulse_ - dt_seconds / 0.12f);

    // Normalise the display by the snapshot energy so a hard hit does not throw
    // the surface off screen, while soft hits stay visible.
    float norm = 1.0f;
    if (snap.energy > 1e-4f) norm = 1.0f / std::max(0.35f, snap.energy);

    float peak = 0.0f;

    // Radial basis for this frame: one row per ring, one column per mode. Without
    // it every vertex re-evaluates J_n, which is thousands of redundant calls.
    float radial[kMaxV + 1][core::kModeCount];
    for (int v = 0; v <= grid_v_; ++v) {
        const float rho = static_cast<float>(v) / static_cast<float>(grid_v_);
        for (int i = 0; i < core::kModeCount; ++i)
            radial[v][i] =
                static_cast<float>(core::radial_shape(table.modes[i].n, table.modes[i].m, rho));
    }

    for (int v = 0; v <= grid_v_; ++v) {
        const float rho = static_cast<float>(v) / static_cast<float>(grid_v_);
        for (int u = 0; u <= grid_u_; ++u) {
            const float phi = 2.0f * kPiF * static_cast<float>(u) / static_cast<float>(grid_u_);

            float h = 0.0f;
            for (int i = 0; i < core::kModeCount; ++i) {
                const core::Mode &md = table.modes[i];
                const float a = snap.amplitude[i];
                if (a == 0.0f) continue;
                const float angular =
                    (md.n == 0) ? 1.0f
                                : std::cos(static_cast<float>(md.n) * (phi - snap.strike_phi));
                h += a * radial[v][i] * angular;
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
            const Vector3 tu{-r * std::sin(phi) * dphi, dh_du * kHeightGain,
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

    draw_loading(view, stick);
    draw_stick(view, stick);
    draw_axes(view, kRadius);
    EndMode3D();
    EndTextureMode();

    return rt->texture.id;
}

// Draws the beater: a felt-headed mallet whose tip sits at the strike point on
// the head, angled by the tilt parameter. The stick's contact point is derived
// from the same radius and azimuth the synth uses, so what you see is where the
// head was actually hit.
//
// Geometry notes, because the first version looked wrong for three reasons:
//  - the shaft started at the skin and passed straight through the head, so the
//    head and shaft read as separate objects instead of one mallet;
//  - the shaft was a thin 0.13-radius rod, which looks like a pencil;
//  - the head was a flat white ball with no felt texture.
// The head is now built first, the shaft starts at the top of the head, and the
// proportions are a real timpani mallet: a wound felt ball on a tapered wooden
// shaft with a grip band.
void MembraneRenderer::draw_stick(const ViewState &view, const StickPlacement &stick)
{
    const float angle = stick.azimuth_deg * (kPiF / 180.0f);
    const float rho = std::clamp(stick.radius, 0.0f, 1.0f);
    const float tip_r = rho * kRadius;

    // The head surface height at the strike point, so the mallet meets the skin
    // rather than floating above or sinking through it.
    const int u_idx = static_cast<int>((angle / (2.0f * kPiF)) * grid_u_ + 0.5f) % grid_u_;
    const int v_idx = std::clamp(static_cast<int>(rho * grid_v_ + 0.5f), 0, grid_v_);
    const int idx = v_idx * (grid_u_ + 1) + u_idx;
    const float surface_y = positions_[idx * 3 + 1];

    const Vector3 tip{tip_r * std::cos(angle), surface_y, tip_r * std::sin(angle)};

    // Raised position: height 0 rests the mallet on the skin, 1 lifts it clear.
    // The total reach stays under the axes box height so it stays in frame.
    const float hover = stick.height * 2.4f;

    // On impact the mallet jabs downward, which is what the strike pulse is for.
    const float jab = strike_pulse_ * 0.40f;
    const float lift = std::max(0.0f, hover - jab);

    // Shaft direction: up from the tip, leaning by the tilt. The lean is applied in
    // the TANGENTIAL direction, i.e. across the head rather than along the radius.
    //
    // This matters for legibility, not just taste. The lean was originally radial,
    // which at the default azimuth points almost exactly along the camera's view
    // axis, so a 58-degree tilt still rendered as a vertical stick: the lean was
    // there but pointing away from the viewer. Leaning across the head puts the
    // angle in the screen plane, so it reads as an angled stick, and it is also
    // how a player actually holds a mallet across a drum.
    const float tilt = stick.tilt_deg * (kPiF / 180.0f);
    const float shaft_len = 4.6f;
    const Vector3 tangent{-std::sin(angle), 0.0f, std::cos(angle)};
    const Vector3 lean{tangent.x * std::sin(tilt), std::cos(tilt), tangent.z * std::sin(tilt)};

    // Mallet head: a felt ball sitting on the skin. The shaft starts at the top
    // of this ball, so the two parts join instead of overlapping.
    const float head_radius = 0.52f;
    const Vector3 contact{tip.x, tip.y + lift, tip.z};
    const Vector3 head_centre{contact.x + lean.x * head_radius, contact.y + lean.y * head_radius,
                              contact.z + lean.z * head_radius};

    const Vector3 base{head_centre.x + lean.x * head_radius,
                       head_centre.y + lean.y * head_radius,
                       head_centre.z + lean.z * head_radius};
    const Vector3 top{base.x + lean.x * shaft_len, base.y + lean.y * shaft_len,
                      base.z + lean.z * shaft_len};

    const Color head_col{214, 202, 186, 255};
    const Color shaft_col{184, 138, 92, 255};
    const Color grip_col{74, 62, 50, 255};
    const Color contact_mark{150, 156, 170, 140};

    // Contact marker on the head, so the strike point is unambiguous even when
    // the mallet is raised high. Drawn before the lit props, unlit, because it is
    // a flat annotation on the surface rather than an object.
    DrawCylinderEx(Vector3{tip.x, tip.y + 0.01f, tip.z}, Vector3{tip.x, tip.y + 0.02f, tip.z}, 0.32f,
                   0.32f, 20, contact_mark);

    // The beater is drawn with a Blinn-Phong shader: raylib's default material is
    // unlit, so without it the mallet collapses to a flat silhouette.
    if (!shader_attempted_) {
        prop_shader_.create();
        shader_attempted_ = true;
    }
    const bool lit = prop_shader_.ready();
    if (lit) prop_shader_.begin();

    // Felt head.
    DrawSphereEx(head_centre, head_radius, 14, 18, head_col);

    // Shaft: tapered wood from the top of the head upward.
    DrawCylinderEx(base, top, 0.19f, 0.12f, 14, shaft_col);

    // Grip band near the top, where a player's hand would be on a real mallet.
    const Vector3 grip_a{top.x - lean.x * 0.55f, top.y - lean.y * 0.55f, top.z - lean.z * 0.55f};
    const Vector3 grip_b{top.x - lean.x * 0.28f, top.y - lean.y * 0.28f, top.z - lean.z * 0.28f};
    DrawCylinderEx(grip_a, grip_b, 0.205f, 0.20f, 14, grip_col);

    if (lit) prop_shader_.end();

    (void)view;
}

// Disc of the loaded patch, drawn just above the skin so it reads as material on
// the head rather than as a shading artefact. The syahi is what makes a tabla
// pitched, so showing it is the visual counterpart of the sound.
void MembraneRenderer::draw_loading(const ViewState &view, const StickPlacement &stick)
{
    (void)view;
    if (!(stick.load_radius > 0.002f)) return;

    const float r = std::clamp(stick.load_radius, 0.0f, 0.98f) * kRadius;
    // Opaque and dark: the syahi is a black paste, and a translucent disc was
    // invisible against the wireframe.
    const Color patch{48, 38, 33, 255};
    const Color rim{78, 64, 55, 255};

    // The patch follows the displaced head, so it must be drawn at the height of
    // the surface under it rather than at a fixed plane, or it floats above the
    // skin when the head moves.
    const float lift = heights_[0] * kHeightGain + 0.02f;

    DrawCylinderEx(Vector3{0.0f, lift, 0.0f}, Vector3{0.0f, lift + 0.014f, 0.0f}, r, r, 56, rim);
    DrawCylinderEx(Vector3{0.0f, lift + 0.018f, 0.0f}, Vector3{0.0f, lift + 0.032f, 0.0f},
                   r * 0.93f, r * 0.93f, 56, patch);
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
