#pragma once

#include "UiCanvas.hpp"
#include "../app/ThirdPersonCamera.hpp"
#include "../physics/CollisionWorld.hpp"

#include <map>

namespace umbra {
class WorldHud {
public:
    enum class Icon { Question, Eye, Danger, Edge, Timer, Lift, Use, Aim, Done, Lock };
    struct Item {
        Icon icon;
        float x, y, halfWidth, halfHeight;
        float value = 0, angle = 0, alpha = 1;
        std::wstring_view label{};
        int seconds = 0;
        bool drag = false;
    };

    void begin(int width, int height, int scale, const CameraView& view, Vec3 shake,
               double elapsed, bool debug, bool bottomHint);
    void threat(const CollisionWorld& collision, unsigned id, Vec3 anchor, bool watching,
                bool investigating, float alert, bool monitor = false);
    void lampLock(Vec3 anchor, std::wstring_view label);
    void timer(const CollisionWorld& collision, Vec3 anchor, float remaining, float seconds);
    void prompt(const CollisionWorld& collision, Vec3 anchor, std::optional<ObjectId> id, Icon icon,
                std::wstring_view label, float progress, bool drag);
    void draw(UiCanvas& canvas) const;
    const std::vector<Item>& items() const { return items_; }

private:
    struct Projection { float x, y, depth; };
    Projection project(Vec3 point) const;
    bool inside(Projection point) const;
    bool place(Item item);
    std::vector<Item> items_;
    std::map<unsigned,double> edges_;
    CameraView view_{};
    float w_ = 0, h_ = 0, dx_ = 0, dy_ = 0;
    double time_ = 0;
    bool debug_ = false, hint_ = false;
};
}
