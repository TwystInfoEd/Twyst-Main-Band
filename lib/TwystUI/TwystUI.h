#ifndef TWYST_UI_H
#define TWYST_UI_H

#include <Arduino.h>
#include "../LCD_1inch28_Touch/GUI_Paint.h"
#include "../LCD_1inch28_Touch/Touch_Driver.h"

// Basic rectangle structure
struct UIRect {
    uint16_t x; uint16_t y; uint16_t w; uint16_t h; // axis-aligned bounding box
    UIRect() : x(0), y(0), w(0), h(0) {}
    UIRect(uint16_t _x,uint16_t _y,uint16_t _w,uint16_t _h):x(_x),y(_y),w(_w),h(_h){}

    bool contains(uint16_t px, uint16_t py) const {
        return px >= x && px < (x + w) && py >= y && py < (y + h);
    }
};

// Forward declarations
class UIElement;

// Simple dirty region manager (single rectangle merge to keep RAM tiny)
class DirtyRegionManager {
public:
    DirtyRegionManager() : _dirty(false), _rect() {}
    void mark(const UIRect &r) {
        if(!_dirty) { _rect = r; _dirty = true; return; }
        // merge rectangles conservatively
        uint16_t x1 = min(_rect.x, r.x);
        uint16_t y1 = min(_rect.y, r.y);
        uint16_t x2 = max<uint16_t>(_rect.x + _rect.w - 1, r.x + r.w - 1);
        uint16_t y2 = max<uint16_t>(_rect.y + _rect.h - 1, r.y + r.h - 1);
        _rect.x = x1; _rect.y = y1; _rect.w = x2 - x1 + 1; _rect.h = y2 - y1 + 1;
    }
    bool hasDirty() const { return _dirty; }
    UIRect take() { _dirty = false; return _rect; }
private:
    bool _dirty; UIRect _rect;
};

// Base UI element
class UIElement {
public:
    UIElement(uint16_t x,uint16_t y,uint16_t w,uint16_t h):_bounds(x,y,w,h),_visible(true){}
    virtual ~UIElement(){}
    virtual void draw() = 0; // draw into backing buffer using Paint_* APIs
    virtual void onTouch(uint16_t x,uint16_t y,uint8_t gesture) {} // override if interactive
    const UIRect &bounds() const { return _bounds; }
    void show(bool v=true){ if(_visible!=v){ _visible=v; markDirty(); } }
    bool visible() const { return _visible; }
    void markDirty();
protected:
    UIRect _bounds; bool _visible; 
};

// Label element
class UILabel : public UIElement {
public:
    UILabel(uint16_t x,uint16_t y,const char *text,sFONT *font= &Font16,uint16_t fg=BLACK,uint16_t bg=WHITE)
    : UIElement(x,y,0,0), _text(text), _font(font), _fg(fg), _bg(bg) {
        // approximate width/height from font metrics
        _bounds.w = strlen(text) * _font->Width;
        _bounds.h = _font->Height;
    }
    void setText(const char *t){ _text = t; markDirty(); }
    void setColors(uint16_t fg,uint16_t bg){ _fg=fg; _bg=bg; markDirty(); }
    void draw() override {
        if(!_visible) return;
        Paint_DrawString_EN(_bounds.x,_bounds.y,_text,_font,_bg,_fg);
    }
private:
    const char *_text; sFONT *_font; uint16_t _fg,_bg; 
};

// Simple button (rectangle fill + label centered)
class UIButton : public UIElement {
public:
    UIButton(uint16_t x,uint16_t y,uint16_t w,uint16_t h,const char *label,sFONT *font=&Font16,
             uint16_t bg=GRAY,uint16_t fg=BLACK,uint16_t accent=BLUE)
    : UIElement(x,y,w,h),_label(label),_font(font),_bg(bg),_fg(fg),_accent(accent),_pressed(false),_cb(nullptr){}
    void setCallback(void (*cb)(UIButton&)){ _cb = cb; }
    void draw() override {
        if(!_visible) return;
        uint16_t fillColor = _pressed ? _accent : _bg;
        Paint_DrawRectangle(_bounds.x,_bounds.y,_bounds.x+_bounds.w-1,_bounds.y+_bounds.h-1,fillColor,DOT_PIXEL_1X1,DRAW_FILL_FULL);
        // center text
        uint16_t tw = strlen(_label)*_font->Width; uint16_t th = _font->Height;
        uint16_t tx = _bounds.x + (_bounds.w - tw)/2; uint16_t ty = _bounds.y + (_bounds.h - th)/2;
        Paint_DrawString_EN(tx,ty,_label,_font,fillColor,_fg);
        // border
        Paint_DrawRectangle(_bounds.x,_bounds.y,_bounds.x+_bounds.w-1,_bounds.y+_bounds.h-1,_fg,DOT_PIXEL_1X1,DRAW_FILL_EMPTY);
    }
    void onTouch(uint16_t x,uint16_t y,uint8_t gesture) override {
        if(!visible()) return;
        if(!_bounds.contains(x,y)) return;
        if(gesture == CLICK || gesture == DOUBLE_CLICK){ _pressed = true; markDirty(); if(_cb) _cb(*this); }
        if(gesture == UP || gesture == LONG_PRESS){ _pressed = false; markDirty(); }
    }
private:
    const char *_label; sFONT *_font; uint16_t _bg,_fg,_accent; bool _pressed; void (*_cb)(UIButton&); // not used currently
};

// Screen manager keeps list of elements and redraws only dirty region
class UIScreen {
public:
    UIScreen():_count(0){}
    void add(UIElement *el){ if(_count < MAX_ELEMENTS){ _elements[_count++] = el; el->markDirty(); } }
    void markDirty(const UIRect &r){ _dirty.mark(r); }
    void drawIfDirty(){
        if(!_dirty.hasDirty()) return;
        UIRect r = _dirty.take();
        // clip to screen
        uint16_t x2 = min<uint16_t>(r.x + r.w - 1, LCD_WIDTH-1);
        uint16_t y2 = min<uint16_t>(r.y + r.h - 1, LCD_HEIGHT-1);
        Paint_ClearWindows(r.x,r.y,x2,y2,WHITE); // clear background region
        // redraw elements intersecting region
        for(uint8_t i=0;i<_count;i++){
            UIElement *el = _elements[i];
            if(!el->visible()) continue;
            if(intersects(r, el->bounds())) el->draw();
        }
    }
    void dispatchTouch(uint16_t x,uint16_t y,uint8_t gesture){
        for(uint8_t i=0;i<_count;i++){
            _elements[i]->onTouch(x,y,gesture);
        }
    }
private:
    static const uint8_t MAX_ELEMENTS = 12; // keep tiny
    UIElement* _elements[MAX_ELEMENTS];
    uint8_t _count;
    DirtyRegionManager _dirty;

    bool intersects(const UIRect &a,const UIRect &b){
        return !(b.x > a.x + a.w -1 || b.x + b.w -1 < a.x || b.y > a.y + a.h -1 || b.y + b.h -1 < a.y);
    }
};

// Global helper so elements can mark screen dirty without storing pointer
extern UIScreen *gActiveScreen;

inline void UIElement::markDirty(){ if(gActiveScreen) gActiveScreen->markDirty(_bounds); }

#endif // TWYST_UI_H
