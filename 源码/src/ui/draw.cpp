#include "draw.h"
#include <algorithm>
#include <cmath>

namespace ui {
//                       bg        side      card      card2     line      ink       mute      faint     accent    onAccent  good      warn      bad       info
const Theme kDark{0x111416, 0x0c0f10, 0x1a1e21, 0x23292d, 0x2c3338, 0xeceae4, 0x9ba3a7, 0x788186, 0xf0b04a, 0x1c1405, 0x67c597, 0xf0b04a, 0xf07a6a, 0x7fb2e0, true};
const Theme kLight{0xf4f3ef, 0xeae8e2, 0xffffff, 0xf0eee8, 0xdcd9d1, 0x1d2225, 0x5a6266, 0x737b7f, 0xb8720a, 0xffffff, 0x237a50, 0x9a5c00, 0xc0392b, 0x2a68a3, false};
static D2D1_COLOR_F col(UINT32 c, float a) { return {((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f, a}; }
static std::wstring wide(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n); return w; }
template <class T> static void rel(T*& p) { if (p) { p->Release(); p = nullptr; } }

bool Canvas::init(HWND w) {
    hwnd = w; if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr, (void**)&f2_))) return false; if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&fw_))) return false;
    struct D { F f; const wchar_t* n; float s; DWRITE_FONT_WEIGHT w; }; const wchar_t* cn = L"Microsoft YaHei UI"; const D d[] = {{F::H1, cn, 28, DWRITE_FONT_WEIGHT_BOLD}, {F::H2, cn, 20, DWRITE_FONT_WEIGHT_BOLD}, {F::H3, cn, 16, DWRITE_FONT_WEIGHT_BOLD}, {F::Body, cn, 14.5f, DWRITE_FONT_WEIGHT_NORMAL}, {F::Small, cn, 13, DWRITE_FONT_WEIGHT_NORMAL}, {F::Tiny, cn, 12, DWRITE_FONT_WEIGHT_NORMAL}, {F::Num, L"Bahnschrift", 30, DWRITE_FONT_WEIGHT_NORMAL}, {F::Big, L"Bahnschrift", 64, DWRITE_FONT_WEIGHT_NORMAL}, {F::Mono, L"Consolas", 13, DWRITE_FONT_WEIGHT_NORMAL}};
    for (auto& x : d) { IDWriteTextFormat* t = nullptr; if (SUCCEEDED(fw_->CreateTextFormat(x.n, nullptr, x.w, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, x.s, L"zh-cn", &t))) { if (x.f == F::Body || x.f == F::Small || x.f == F::Tiny) t->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, x.s * 1.62f, x.s * 1.2f); fmt_[x.f] = t; } }
    return true;
}
void Canvas::setDpi(float d) { dpi_ = d; if (rt_) rt_->SetDpi(d, d); }
void Canvas::resize() { RECT r; GetClientRect(hwnd, &r); if (rt_) rt_->Resize({(UINT32)r.right, (UINT32)r.bottom}); W = r.right * 96 / dpi_; H = r.bottom * 96 / dpi_; }
bool Canvas::begin() {
    if (!rt_) { RECT r; GetClientRect(hwnd, &r); D2D1_RENDER_TARGET_PROPERTIES p{}; p.pixelFormat = {DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_UNKNOWN}; p.dpiX = p.dpiY = dpi_; D2D1_HWND_RENDER_TARGET_PROPERTIES h{hwnd, {(UINT32)std::max(1L, r.right), (UINT32)std::max(1L, r.bottom)}, D2D1_PRESENT_OPTIONS_NONE}; if (FAILED(f2_->CreateHwndRenderTarget(&p, &h, &rt_))) return false; auto z = col(0, 1); D2D1_BRUSH_PROPERTIES bp{1.f, {1, 0, 0, 1, 0, 0}}; rt_->CreateSolidColorBrush(&z, &bp, &b_); rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE); }
    resize(); ULONGLONG n = GetTickCount64(); dt_ = last_ ? std::min(0.05f, (n - last_) / 1000.f) : 0.016f; last_ = n; animating = !click_.empty() || enter_ || pend_; hot_.clear(); cursorHand_ = false; order_.clear(); clips_.clear(); rt_->BeginDraw(); auto c = col(t.bg, 1); rt_->Clear(&c); return true;
}
void Canvas::end() {
    click_.clear(); if (enter_) enter_ = false; HRESULT e = rt_->EndDraw(0, 0); if (e == (HRESULT)D2DERR_RECREATE_TARGET) { rel(b_); rel(rt_); InvalidateRect(hwnd, nullptr, FALSE); }
    if (pend_) { if (order_.empty()) pend_ = 0; else { auto it = std::find(order_.begin(), order_.end(), focus_); int i = it == order_.end() ? (pend_ > 0 ? 0 : (int)order_.size() - 1) : (int)((it - order_.begin() + pend_ + order_.size()) % order_.size()); focus_ = order_[i]; ring_ = true; pend_ = 0; InvalidateRect(hwnd, nullptr, FALSE); } }
    for (auto it = lc_.begin(); it != lc_.end();) if (++it->second.age > 90) { it->second.l->Release(); it = lc_.erase(it); } else ++it;
    SetCursor(LoadCursorW(nullptr, cursorHand_ ? (LPCWSTR)IDC_HAND : (LPCWSTR)IDC_ARROW));
}
ID2D1SolidColorBrush* Canvas::br(UINT32 c, float a) { auto x = col(c, a); b_->SetColor(&x); return b_; }
void Canvas::rect(Rc r, UINT32 c, float q, float a) { D2D1_RECT_F f{r.x, r.y, r.x + r.w, r.y + r.h}; if (q > 0) { D2D1_ROUNDED_RECT rr{f, q, q}; rt_->FillRoundedRectangle(&rr, br(c, a)); } else rt_->FillRectangle(&f, br(c, a)); }
void Canvas::stroke(Rc r, UINT32 c, float q, float w, float a) { D2D1_ROUNDED_RECT rr{{r.x + w / 2, r.y + w / 2, r.x + r.w - w / 2, r.y + r.h - w / 2}, q, q}; rt_->DrawRoundedRectangle(&rr, br(c, a), w, nullptr); }
void Canvas::line(float a, float b, float c, float d, UINT32 k, float w, float al) { rt_->DrawLine({a, b}, {c, d}, br(k, al), w, nullptr); }
void Canvas::circle(float x, float y, float r, UINT32 c, float a) { D2D1_ELLIPSE e{{x, y}, r, r}; rt_->FillEllipse(&e, br(c, a)); }
void Canvas::ring(float x, float y, float r, UINT32 c, float w, float a) { D2D1_ELLIPSE e{{x, y}, r, r}; rt_->DrawEllipse(&e, br(c, a), w, nullptr); }
void Canvas::clip(Rc r) { D2D1_RECT_F f{r.x, r.y, r.x + r.w, r.y + r.h}; rt_->PushAxisAlignedClip(&f, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); clips_.push_back(r); }
void Canvas::unclip() { rt_->PopAxisAlignedClip(); clips_.pop_back(); }
IDWriteTextLayout* Canvas::layout(const std::string& s, F f, float w) {
    char k[40]; snprintf(k, 40, "%d|%.1f|", (int)f, w); auto key = k + s; auto it = lc_.find(key); if (it != lc_.end()) { it->second.age = 0; return it->second.l; }
    auto ws = wide(s); IDWriteTextLayout* l = nullptr; fw_->CreateTextLayout(ws.c_str(), (UINT32)ws.size(), fmt_[f], w > 0 ? w : 8000, 8000, &l); if (!l) return nullptr; if (w <= 0) l->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); lc_[key] = {l, 0}; return l;
}
float Canvas::measure(const std::string& s, F f, float w, float* wd) { auto* l = layout(s, f, w); if (!l) return 0; DWRITE_TEXT_METRICS m; l->GetMetrics(&m); if (wd) *wd = m.widthIncludingTrailingWhitespace; return m.height; }
float Canvas::text(float x, float y, float w, const std::string& s, F f, UINT32 c, int al, float a) { if (s.empty()) return 0; auto* l = layout(s, f, w); if (!l) return 0; DWRITE_TEXT_METRICS m; l->GetMetrics(&m); if (al) x += ((w > 0 ? w : 0) - m.width) * (al == 1 ? 0.5f : 1.f); if (y + m.height > -20 && y < H + 20) rt_->DrawTextLayout({x, y}, l, br(c, a), D2D1_DRAW_TEXT_OPTIONS_CLIP); return m.height; }

float Canvas::anim(const std::string& id, float to, float sp) { auto it = an_.find(id); if (it == an_.end()) { an_[id] = to; return to; } float& v = it->second; if (std::fabs(v - to) < 0.004f * std::max(1.f, std::fabs(to))) { v = to; return v; } v += (to - v) * std::min(1.f, dt_ * sp); animating = true; return v; }
bool Canvas::area(const std::string& id, Rc r, bool hand, bool foc) {
    bool vis = true; for (auto& c : clips_) if (!c.in(mx, my)) vis = false; bool h = vis && r.in(mx, my); if (h) { hot_ = id; if (hand) cursorHand_ = true; } if (foc) order_.push_back(id);
    if (enter_ && ring_ && focus_ == id) { enter_ = false; return true; } return h && click_ == id;
}
bool Canvas::button(const std::string& id, Rc r, const std::string& lab, B k, bool on) {
    bool c = on && area(id, r); bool h = on && hot_ == id, p = h && act_ == id; float q = anim("h" + id, h ? 1.f : 0.f), d = anim("p" + id, p ? 1.f : 0.f, 30); Rc s{r.x + d * 1.5f, r.y + d, r.w - d * 3, r.h - d * 2}; float al = on ? 1.f : 0.45f;
    UINT32 fg = t.ink; if (k == B::Primary) { rect(s, t.accent, 10, al); if (q > 0) rect(s, 0xffffff, 10, q * 0.12f); fg = t.onAccent; } else if (k == B::Quiet) { rect(s, t.card2, 10, al); if (q > 0) rect(s, t.ink, 10, q * 0.06f); } else if (k == B::Danger) { stroke(s, t.bad, 10, 1.2f, al); if (q > 0) rect(s, t.bad, 10, q * 0.12f); fg = t.bad; } else { if (q > 0) rect(s, t.ink, 10, q * 0.06f); fg = t.mute; }
    float hgt = measure(lab, F::Body); text(s.x, s.y + (s.h - hgt) / 2, s.w, lab, F::Body, fg, 1, al); if (on && focused(id)) stroke({r.x - 3, r.y - 3, r.w + 6, r.h + 6}, t.info, 12, 2); return c;
}
bool Canvas::toggle(const std::string& id, float x, float y, bool v) { Rc r{x, y, 44, 24}; bool c = area(id, r); float a = anim("t" + id, v ? 1.f : 0.f); rect(r, t.card2, 12); rect(r, t.accent, 12, a); if (!v) stroke(r, t.faint, 12, 1); circle(x + 12 + a * 20, y + 12, 8, v ? t.onAccent : t.mute); if (focused(id)) stroke({x - 3, y - 3, 50, 30}, t.info, 15, 2); return c; }
void Canvas::onMouse(float x, float y) { mx = x; my = y; } void Canvas::onLeave() { mx = my = -1; } void Canvas::onDown() { down = true; act_ = hot_; ring_ = false; } void Canvas::onUp() { down = false; if (!act_.empty() && act_ == hot_) click_ = act_; act_.clear(); } void Canvas::onKeyNav(int d) { pend_ = d; } void Canvas::onEnter() { enter_ = true; }
}
