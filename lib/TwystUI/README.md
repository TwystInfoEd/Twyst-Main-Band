# TwystUI

A tiny, low-RAM UI helper for the 240x240 circular LCD on ESP32-C3 SuperMini.

## Goals
- Minimal footprint (no dynamic allocation, no STL containers)
- Dirty-region redraw (only changed rectangle cleared + repainted)
- Basic elements: label and button; easily extensible
- Simple touch dispatch using existing gesture codes from `Touch_Driver.h`

## Core Concepts
- `UIScreen` holds up to 12 `UIElement*`s. Adding marks them dirty.
- `UIElement` defines `draw()` and optional `onTouch(x,y,gesture)`. Elements call `markDirty()` when state changes.
- Single merged dirty rectangle keeps RAM usage small while still reducing redraw cost.

## Usage
```cpp
#include "TwystUI.h"

static UIScreen screen; // global or static lifetime
UIScreen *gActiveScreen = &screen; // ensure global pointer set (already defined in TwystUI.cpp)

void setup(){
  // after LCD + Paint init
  static UILabel lbl(10,10,"Hello", &Font16, BLACK, WHITE);
  static UIButton btn(60,180,120,40,"Tap", &Font16, GRAY, BLACK, BLUE);
  btn.setCallback([](UIButton &b){ lbl.setText("Tapped!"); });
  screen.add(&lbl);
  screen.add(&btn);
}

void loop(){
  if(gActiveScreen) gActiveScreen->drawIfDirty();
  // When you read a touch:
  // Touch_1IN28_XY pt = Touch_1IN28_Get_Point();
  // gActiveScreen->dispatchTouch(pt.x_point, pt.y_point, pt.Gesture);
}
```

## Adding Touch
In your existing interrupt-driven gesture loop, once you decode coordinates and gesture, call:
```cpp
gActiveScreen->dispatchTouch(XY.x_point, XY.y_point, XY.Gesture);
```
Any element that cares will update itself and mark dirty; next loop iteration repaints only that region.

## Extending
Create a new class inheriting `UIElement` and implement `draw()`. Use `markDirty()` whenever internal state changes. Keep operations inside dirty rectangle boundaries to avoid unnecessary clears.

## Notes
- Circular display: the dirty rectangle approach doesn't mask curvature; for perfectly round clipping you could add a mask function, but for speed we accept square regions.
- If many elements change simultaneously, merged rectangle may grow to most of the screen. For more granularity, upgrade `DirtyRegionManager` to hold a small fixed array of rects.

## Future Ideas
- Fixed small array of up to 4 dirty rects
- Basic layout helper (rows/cols)
- Animated value widgets (progress ring)
