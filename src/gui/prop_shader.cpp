#include "gui/prop_shader.hpp"

#include "core/log.hpp"

#include <raylib.h>

namespace bassel::gui {
namespace {

const char *kVertexShader = R"(
#version 330

in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;

out vec3 fragPosition;
out vec3 fragNormal;
out vec4 fragColor;

void main()
{
    fragPosition = vec3(matModel * vec4(vertexPosition, 1.0));
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

const char *kFragmentShader = R"(
#version 330

in vec3 fragPosition;
in vec3 fragNormal;
in vec4 fragColor;

uniform vec3 lightDir;
uniform float ambient;

out vec4 finalColor;

void main()
{
    vec3 n = normalize(fragNormal);
    vec3 l = normalize(lightDir);

    float ndl = dot(n, l);
    if (!gl_FrontFacing) ndl = -ndl;
    ndl = max(ndl, 0.0);

    vec3 viewDir = normalize(vec3(0.0, 1.0, 0.6));
    vec3 halfVec = normalize(l + viewDir);
    float spec = pow(max(dot(n, halfVec), 0.0), 28.0) * 0.30;

    float lit = ambient + (1.0 - ambient) * ndl;
    vec3 colour = fragColor.rgb * lit + vec3(spec);
    finalColor = vec4(colour, fragColor.a);
}
)";

}

PropShader::PropShader() = default;

PropShader::~PropShader()
{
}

void PropShader::destroy()
{
    if (material_) {
        delete static_cast<Material *>(material_);
        material_ = nullptr;
    }
    if (shader_) {
        Shader *sh = static_cast<Shader *>(shader_);
        UnloadShader(*sh);
        delete sh;
        shader_ = nullptr;
    }
    loc_light_ = -1;
    loc_ambient_ = -1;
}

bool PropShader::create()
{
    if (material_) return true;

    auto *sh = new Shader{};
    *sh = LoadShaderFromMemory(kVertexShader, kFragmentShader);
    if (sh->id == 0) {
        core::log::warn("prop_shader: shader compilation failed, props will be unlit");
        delete sh;
        return false;
    }
    shader_ = sh;

    loc_light_ = GetShaderLocation(*sh, "lightDir");
    loc_ambient_ = GetShaderLocation(*sh, "ambient");

    auto *mat = new Material{};
    *mat = LoadMaterialDefault();
    mat->shader = *sh;
    material_ = mat;

    set_light(light_[0], light_[1], light_[2]);
    set_ambient(ambient_);
    return true;
}

void PropShader::set_light(float x, float y, float z)
{
    light_[0] = x;
    light_[1] = y;
    light_[2] = z;
    if (!shader_ || loc_light_ < 0) return;
    Shader *sh = static_cast<Shader *>(shader_);
    SetShaderValue(*sh, loc_light_, light_, SHADER_UNIFORM_VEC3);
}

void PropShader::set_ambient(float a)
{
    ambient_ = a;
    if (!shader_ || loc_ambient_ < 0) return;
    Shader *sh = static_cast<Shader *>(shader_);
    SetShaderValue(*sh, loc_ambient_, &ambient_, SHADER_UNIFORM_FLOAT);
}

void PropShader::begin()
{
    if (!material_) return;
    BeginShaderMode(static_cast<Material *>(material_)->shader);
}

void PropShader::end()
{
    if (!material_) return;
    EndShaderMode();
}

}
