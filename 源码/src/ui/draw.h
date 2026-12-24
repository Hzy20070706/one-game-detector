#pragma once
// 很小的一套即时绘制界面：Direct2D 画，DirectWrite 排字。没有网页，也就没有任何联网的可能。
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace ui {
struct Rc { float x = 0, y = 0, w = 0, h = 0; bool in(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; } };
struct Theme { UINT32 bg, side, card, card2, line, ink, mute, faint, accent, onAccent, good, warn, bad, info; bool dark; };
extern const Theme kDark, kLight;
enum class F { H1, H2, H3, Body, Small, Tiny, Num, Big, Mono };
enum class B { Primary, Quiet, Ghost, Danger };

class Canvas {
public:
    bool init(HWND w); void resize(); void setDpi(float d);
    bool begin(); void end();            // 一帧
    Theme t = kDark; float W = 0, H = 0;
    // 画
    void rect(Rc r, UINT32 c, float rad = 0, float a = 1); void stroke(Rc r, UINT32 c, float rad = 0, float w = 1, float a = 1); void line(float x0, float y0, float x1, float y1, UINT32 c, float w = 1, float a = 1); void circle(float x, float y, float r, UINT32 c, float a = 1); void ring(float x, float y, float r, UINT32 c, float w, float a = 1);
    void clip(Rc r); void unclip();
    // 排字，返回高度；w<=0 表示一行不折
    float text(float x, float y, float w, const std::string& s, F f, UINT32 c, int align = 0, float a = 1); float measure(const std::string& s, F f, float w = 0, float* wide = nullptr);
    // 控件
    bool button(const std::string& id, Rc r, const std::string& label, B k = B::Quiet, bool on = true); float buttonW(const std::string& label) { float w; measure(label, F::Body, 0, &w); return w + 36; }
    bool toggle(const std::string& id, float x, float y, bool v); bool area(const std::string& id, Rc r, bool hand = true, bool focusable = true); bool hover(const std::string& id) const { return hot_ == id; } bool focused(const std::string& id) const { return ring_ && focus_ == id; }
    // 输入
    float mx = -1, my = -1; bool down = false; void onMouse(float x, float y); void onDown(); void onUp(); void onLeave(); void onKeyNav(int dir); void onEnter(); bool animating = false; float anim(const std::string& id, float to, float speed = 14);
    HWND hwnd = nullptr; bool lost = false;
private:
    IDWriteTextLayout* layout(const std::string& s, F f, float w); ID2D1SolidColorBrush* br(UINT32 c, float a);
    ID2D1Factory* f2_ = nullptr; IDWriteFactory* fw_ = nullptr; ID2D1HwndRenderTarget* rt_ = nullptr; ID2D1SolidColorBrush* b_ = nullptr; std::map<F, IDWriteTextFormat*> fmt_; float dpi_ = 96;
    std::string hot_, act_, click_, focus_; bool ring_ = false, enter_ = false; std::vector<std::string> order_; std::vector<Rc> clips_; std::unordered_map<std::string, float> an_; ULONGLONG last_ = 0; float dt_ = 0; bool cursorHand_ = false; int pend_ = 0;
    struct LC { IDWriteTextLayout* l; int age; }; std::unordered_map<std::string, LC> lc_;
};
}
