#pragma once

namespace bassel::gui {

class PropShader {
public:
    PropShader();
    ~PropShader();

    PropShader(const PropShader &) = delete;
    PropShader &operator=(const PropShader &) = delete;

    bool create();

    void destroy();

    void *material() const { return material_; }

    bool ready() const { return material_ != nullptr; }

    void set_light(float x, float y, float z);
    void set_ambient(float a);

    void begin();
    void end();

private:
    void *material_ = nullptr;
    void *shader_ = nullptr;
    int loc_light_ = -1;
    int loc_ambient_ = -1;
    float light_[3] = {-0.35f, 0.86f, 0.37f};
    float ambient_ = 0.45f;
};

}
