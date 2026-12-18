#include "WorldHud.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace umbra {
namespace {
constexpr unsigned ink = 0x172039, cream = 0xfff1ce, gold = 0xffc857;
constexpr unsigned green = 0x65d6bb, amber = 0xff9e45, red = 0xf65463;
constexpr float pi = 3.14159265f;

bool blocked(const CollisionWorld& collision, Vec3 eye, Vec3 point, std::optional<ObjectId> id = {}) {
    return collision.castSegment(eye,point,CollisionMask::Sight,0,id,true).has_value();
}
}

void WorldHud::begin(int width, int height, int scale, const CameraView& view, Vec3 shake,
                     double elapsed, bool debug, bool bottomHint) {
    const float s = std::min(width/1280.f,height/720.f)*scale*.01f;
    w_ = width/s;
    h_ = height/s;
    dx_ = -shake.x/s;
    dy_ = shake.y/s;
    view_ = view;
    time_ = elapsed;
    debug_ = debug;
    hint_ = bottomHint;
    items_.clear();
}

WorldHud::Projection WorldHud::project(Vec3 p) const {
    const auto screen = view_.project(p,w_,h_);
    return {screen.x+dx_,screen.y+dy_,screen.z};
}

bool WorldHud::inside(Projection p) const {
    return p.depth >= CameraView::nearPlane && p.depth <= CameraView::farPlane &&
           p.x >= 0 && p.x <= w_ && p.y >= 0 && p.y <= h_;
}

bool WorldHud::place(Item item) {
    const float a = item.halfWidth, b = item.halfHeight;
    const float x = std::clamp(item.x,a+12,w_-a-12);
    const float y = std::clamp(item.y,b+12,h_-b-12);
    // Prefer a vertical stack. Never shift an edge arrow into the play area.
    const bool edge = item.icon==Icon::Edge;
    const float stride = edge ? 55.f : 2*b+9;
    for (int i=0; i<(edge ? 17 : 7); ++i) {
        const int offset = (i%2 ? -1 : 1)*((i+1)/2);
        const bool horizontal = edge ? y<=b+13 || y>=h_-b-13 : i>=5;
        item.x = x + (horizontal ? offset*stride : 0);
        item.y = y + (horizontal ? 0 : offset*stride);
        const float l = item.x-a, r = item.x+a, t = item.y-b, bottom = item.y+b;
        if (l<10 || r>w_-10 || t<10 || bottom>h_-10) continue;
        if ((l<332 && t<112) || (l<172 && bottom>h_-122)) continue;
        if (debug_ && r>w_*.45f && bottom>h_*.69f) continue;
        if (hint_ && (debug_ ? r>w_-285 && t<75 :
            r>w_*.5f-135 && l<w_*.5f+135 && bottom>h_-87)) continue;
        if (l<w_*.5f+15 && r>w_*.5f-15 && t<h_*.5f+15 && bottom>h_*.5f-15) continue;
        const bool overlap = std::any_of(items_.begin(),items_.end(),[&](const Item& other) {
            return std::abs(other.x-item.x)<a+other.halfWidth+5 &&
                   std::abs(other.y-item.y)<b+other.halfHeight+5;
        });
        if (!overlap) {
            items_.push_back(item);
            return true;
        }
    }
    return false;
}

void WorldHud::threat(const CollisionWorld& collision, unsigned id, Vec3 anchor, bool watching,
                      bool investigating, float alert, bool monitor) {
    auto previous = edges_.find(id);
    if (!watching && !investigating && previous==edges_.end()) return;
    auto top = anchor;
    if (!monitor) top.y += .38f;
    const auto p = project(top);
    Vec3 torso = anchor;
    if (!monitor) torso.y -= .48f;
    const auto body = project(torso);
    if (blocked(collision,view_.eye,anchor) && blocked(collision,view_.eye,torso)) {
        edges_.erase(id);
        return;
    }
    if (inside(p) || inside(body) || inside(project(anchor))) {
        edges_.erase(id);
        if (!watching && !investigating) return;
        const float radius = std::clamp(32.f-.95f*p.depth,18.f,30.f);
        const auto icon = !watching ? Icon::Question : alert>=.78f ? Icon::Danger : Icon::Eye;
        const auto point = inside(p) ? p : body;
        place({icon,point.x,point.y-radius-10,radius,radius,alert});
        return;
    }
    if (watching) previous = edges_.insert_or_assign(id,time_).first;
    if (previous==edges_.end()) return;
    const float alpha = 1-float(time_-previous->second)/.24f;
    if (alpha<=0) {
        edges_.erase(previous);
        return;
    }
    // For a source behind the camera, keep its left/right bearing and point down.
    const float x = p.x-w_*.5f;
    const float y = p.depth<=0 ? .5f*h_*CameraView::focal*std::max(.01f,-p.depth)/CameraView::nearPlane :
                                  p.y-h_*.5f;
    const float factor = 1/std::max(std::abs(x)/(w_*.5f-34),std::abs(y)/(h_*.5f-34));
    place({Icon::Edge,w_*.5f+x*factor,h_*.5f+y*factor,22,22,alert,std::atan2(y,x),alpha});
}

void WorldHud::lampLock(Vec3 anchor, std::wstring_view label) {
    const auto p = project(anchor);
    if (!inside(p)) return;
    // Keep the diamond centered on the bulb. Only the key badge can move.
    items_.push_back({Icon::Lock,p.x,p.y,25,25});
    Item badge{Icon::Aim,p.x+98,p.y,61,25};
    badge.label = label;
    place(badge);
}

void WorldHud::timer(const CollisionWorld& collision, Vec3 anchor, float remaining, float seconds) {
    const auto p = project(anchor);
    if (remaining<=0 || seconds<=0 || !inside(p) || blocked(collision,view_.eye,anchor)) return;
    const float r = std::clamp(34.f-.65f*p.depth,23.f,32.f);
    Item item{Icon::Timer,p.x,p.y-r-16,r,r,remaining/seconds};
    item.seconds = int(std::ceil(remaining));
    place(item);
}

void WorldHud::prompt(const CollisionWorld& collision, Vec3 anchor, std::optional<ObjectId> id, Icon icon,
                      std::wstring_view label, float progress, bool drag) {
    const auto p = project(anchor);
    if (!inside(p) || blocked(collision,view_.eye,anchor,id)) return;
    const float half = icon==Icon::Lift || icon==Icon::Done ? 26 : (drag ? 98 : 61);
    // A centered pickup can otherwise cover the exhibit and the player's head.
    const float offset = !drag && std::abs(p.x-w_*.5f)<58 && p.y>h_*.32f ? half+49 : 0;
    Item item{icon,p.x+offset,p.y-49,half,25,progress};
    item.label = label;
    item.drag = drag;
    if (drag) {
        // The track runs along world X. Project its tangent at the object.
        anchor.x += .1f;
        const auto along = project(anchor);
        item.angle = std::atan2(along.y-p.y,along.x-p.x);
    }
    place(item);
}

void WorldHud::draw(UiCanvas& ui) const {
    if (items_.empty()) return;
    using U = UiCanvas;
    ui.begin(w_,h_);
    for (const auto& item : items_) {
        const float x = item.x, y = item.y, r = item.halfHeight;
        const unsigned tint = item.value>=.78f ? red : amber;
        if (item.icon==Icon::Lock) {
            ui.box(x-r,y-r,2*r,2*r,0,ink,1,U::Diamond);
            ui.box(x-r,y-r,2*r,2*r,1,gold,1,U::Diamond);
            continue;
        }
        if (item.icon==Icon::Edge) {
            ui.box(x-r,y-r,2*r,2*r,r,ink,item.alpha);
            ui.box(x-r+2,y-r+2,2*r-4,2*r-4,item.angle,tint,item.alpha,U::Arrow);
            continue;
        }
        if (item.icon==Icon::Use || item.icon==Icon::Aim) {
            const float down = item.value>0 ? 4.f : 0;
            ui.box(x-60,y-24,120,51,15,ink);
            ui.box(x-57,y-21,114,42,12,cream);
            ui.box(x-52,y-17+down,35,34,8,down ? green : gold);
            ui.text(item.icon==Icon::Aim ? L"Q" : L"E",x-35,y+7+down,21,ink,0,true);
            ui.text(item.label,x+19,y+8,22,ink,0,true);
            if (item.drag) for (int side : {-1,1}) {
                const float left = x+side*79-18;
                ui.box(left,y-18,36,36,18,ink);
                const float angle = std::cos(item.angle)*side<0 ? item.angle+pi : item.angle;
                ui.box(left+2,y-16,32,32,angle,gold,1,U::Arrow);
            }
            continue;
        }
        const bool progress = item.icon==Icon::Timer || item.icon==Icon::Lift;
        const unsigned color = progress || item.icon==Icon::Done ? green :
                               item.icon==Icon::Question ? gold : tint;
        ui.box(x-r,y-r,2*r,2*r,r,ink);
        const auto glyph = [&](U::Shape shape, float value, unsigned c, float size) {
            ui.box(x-r*size,y-r*size,2*r*size,2*r*size,value,c,1,shape);
        };
        glyph(U::Arc,1,0x44496b,.97f);
        if (item.value>0) glyph(U::Arc,item.value,color,.97f);
        if (item.icon==Icon::Eye) glyph(U::Eye,0,color,.65f);
        else if (item.icon==Icon::Done) glyph(U::Tick,1,green,.75f);
        else if (item.icon==Icon::Timer)
            ui.text(std::to_wstring(item.seconds),x,y+r*.31f,r*.89f,cream,0,true);
        else if (item.icon==Icon::Lift) glyph(U::Vase,0,cream,.63f);
        else ui.text(item.icon==Icon::Question ? L"?" : L"!",x,y+r*.4f,r*1.12f,color,0,true);
    }
    ui.flush();
}
}
