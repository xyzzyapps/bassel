// A small lit shader used for the beater and other solid props.
//
// Why this exists: raylib's built-in material shader is unlit. It passes the
// vertex colour straight to fragColor, so a DrawSphereEx or DrawCylinderEx call
// renders as a flat silhouette of a single colour. The membrane surface gets
// away with it because its colours encode height (that is the point of the plot),
// but a mallet has to look solid, and a flat silhouette read as a paper cutout.
// Faking lighting by stacking offset primitives does not work either: the depth
// test hides every shell inside the first.
//
// So: one Blinn-Phong shader driven by vertex normals. raylib's generated
// primitives already supply normals, which is what makes this cheap.
#pragma once

namespace bassel::gui {

// Owns the shader and its uniform locations. Create once, after the GL context
// exists; destroy before the context goes away.
class PropShader {
public:
    PropShader();
    ~PropShader();

    PropShader(const PropShader &) = delete;
    PropShader &operator=(const PropShader &) = delete;

    // Compiles the program. Returns false if the driver rejected it, in which
    // case material() stays null and callers fall back to the default material.
    bool create();

    // Unloads the GL objects. Must be called while the context is current; the
    // destructor cannot do it because by then the window (and its context) may
    // already be gone, which is a crash rather than a leak. Idempotent.
    //
    // Note: this unloads the *shader* only. The Material wrapper is plain CPU
    // memory; calling UnloadMaterial on a material produced by
    // LoadMaterialDefault frees the default white texture, which raylib owns and
    // every other material shares, and that is an immediate double free.
    void destroy();

    // The material to hand to DrawMesh / BeginShaderMode. Null before create()
    // or if compilation failed.
    void *material() const { return material_; }

    // True when the shader is usable.
    bool ready() const { return material_ != nullptr; }

    // Light direction in world space, pointing toward the light. Kept as a
    // setter so the GUI can match the camera's mood if it ever wants to.
    void set_light(float x, float y, float z);
    void set_ambient(float a);

    // Applies the current uniforms. raylib requires this per frame because the
    // shader is bound through the material, whose uniforms are re-uploaded.
    void begin();
    void end();

private:
    void *material_ = nullptr; // raylib Material*
    void *shader_ = nullptr;   // raylib Shader*
    int loc_light_ = -1;
    int loc_ambient_ = -1;
    float light_[3] = {-0.35f, 0.86f, 0.37f};
    float ambient_ = 0.45f;
};

} // namespace bassel::gui
