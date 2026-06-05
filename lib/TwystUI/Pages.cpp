#include "Pages.h"
#include <math.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

namespace {
constexpr uint16_t COLOR_BG_DARK = 0x09F2;     // accent blue used for small controls
constexpr uint16_t COLOR_BG_LIGHT = 0xFFFF;    // plain white screen background
constexpr uint16_t COLOR_CARD = 0xFFFF;        // white cards
constexpr uint16_t COLOR_RING_BASE = 0xC618;   // light gray ring
constexpr uint16_t COLOR_RING_PROGRESS = 0x3D9F; // teal progress arc
constexpr uint16_t COLOR_RING_WARN = 0xFD20;   // orange accent for buttons
constexpr uint16_t COLOR_RING_GOOD = 0x07E0;   // green accent
constexpr uint16_t COLOR_TEXT_MUTED = 0xA651;  // muted gray/blue text
constexpr uint16_t COLOR_TEXT_PRIMARY = BLACK;
constexpr uint16_t COLOR_TEXT_INVERT = WHITE;
constexpr uint16_t COLOR_GRAPH_LINE = 0x1AE9;  // cyan-ish line
constexpr uint16_t COLOR_GRAPH_FILL = 0x6D9F;  // lighter cyan for area fill
constexpr uint16_t COLOR_GRAPH_BASELINE = 0x9492; // soft gray line
constexpr float kDegToRad = 3.14159265f / 180.0f;

inline void fillBackground(const UIRect &bounds) {
    Paint_DrawRectangle(bounds.x, bounds.y, bounds.x + bounds.w, bounds.y + bounds.h, COLOR_BG_LIGHT, DOT_PIXEL_1X1, DRAW_FILL_FULL);
}

inline void drawRoundedCard(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color) {
    Paint_DrawRectangle(x + 2, y, x + w - 2, y + h, color, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    Paint_DrawCircle(x + 2, y + 2, 2, color, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    Paint_DrawCircle(x + w - 2, y + 2, 2, color, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    Paint_DrawCircle(x + 2, y + h - 2, 2, color, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    Paint_DrawCircle(x + w - 2, y + h - 2, 2, color, DOT_PIXEL_1X1, DRAW_FILL_FULL);
}

inline void drawArcSegment(int16_t cx, int16_t cy, int16_t outerRadius, int16_t thickness,
                           float startDeg, float sweepDeg, uint16_t color) {
    float step = 2.5f;
    float endDeg = startDeg + sweepDeg;
    if (sweepDeg < 0) {
        step = -step;
    }
    for (float angle = startDeg; (step > 0) ? (angle <= endDeg) : (angle >= endDeg); angle += step) {
    float rad = angle * kDegToRad;
        int16_t xOuter = cx + static_cast<int16_t>(cosf(rad) * outerRadius);
        int16_t yOuter = cy - static_cast<int16_t>(sinf(rad) * outerRadius);
        int16_t innerRadius = outerRadius - thickness;
        int16_t xInner = cx + static_cast<int16_t>(cosf(rad) * innerRadius);
        int16_t yInner = cy - static_cast<int16_t>(sinf(rad) * innerRadius);
        Paint_DrawLine(xInner, yInner, xOuter, yOuter, color, DOT_PIXEL_2X2, LINE_STYLE_SOLID);
    }
}

inline void drawSmallLabel(uint16_t x, uint16_t y, const char *text, sFONT *font, uint16_t color) {
    Paint_DrawString_EN(x, y, text, font, COLOR_CARD, color);
}

inline void drawCenteredText(uint16_t cx, uint16_t y, const char *text, sFONT *font, uint16_t bg, uint16_t fg) {
    uint16_t width = strlen(text) * font->Width;
    uint16_t x = (cx > width / 2) ? cx - width / 2 : 0;
    Paint_DrawString_EN(x, y, text, font, bg, fg);
}
}

UIPager::UIPager(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
    : UIElement(x, y, w, h), _pages{nullptr}, _count(0), _index(0), _loop(true), _lastGestureMs(0) {}

void UIPager::addPage(UIPage *page) {
    if (_count >= MAX_PAGES || !page) return;
    _pages[_count++] = page;
    if (_count == 1) {
        page->onShown();
    }
}

void UIPager::setLoop(bool loop) {
    _loop = loop;
}

void UIPager::setIndex(uint8_t index) {
    if (_count == 0) return;
    if (index >= _count) index = _loop ? (index % _count) : (_count - 1);
    showPage(index);
}

UIPage *UIPager::currentPage() const {
    if (_count == 0) return nullptr;
    return _pages[_index];
}

void UIPager::draw() {
    fillBackground(_bounds);
    if (_count == 0) return;
    _pages[_index]->draw(_bounds);
}

void UIPager::onTouch(uint16_t x, uint16_t y, uint8_t gesture) {
    unsigned long now = millis();
    if ((gesture == LEFT || gesture == RIGHT) && (now - _lastGestureMs > 150)) {
        _lastGestureMs = now;
        if (gesture == LEFT) {
            uint8_t nextIndex = (_index + 1 < _count) ? (_index + 1) : (_loop ? 0 : _index);
            if (nextIndex != _index) showPage(nextIndex);
            return;
        }
        if (gesture == RIGHT) {
            uint8_t prevIndex = (_index == 0) ? (_loop ? _count - 1 : 0) : (_index - 1);
            if (prevIndex != _index) showPage(prevIndex);
            return;
        }
    }
    if (_count == 0) return;
    if (_pages[_index]->onTouch(x, y, gesture)) {
        markDirty();
    }
}

void UIPager::tick() {
    if (_count == 0) return;
    if (_pages[_index]->tick()) {
        markDirty();
    }
}

void UIPager::showPage(uint8_t newIndex) {
    if (newIndex >= _count || newIndex == _index) return;
    _index = newIndex;
    if (_pages[_index]) {
        _pages[_index]->onShown();
    }
    markDirty();
}

WorkoutPage::WorkoutPage()
    : _startMs(0), _pauseAccumMs(0), _lastMillisSnapshot(0), _running(false),
      _pauseButton(), _resetButton(), _lastShownSeconds(0) {}

void WorkoutPage::begin() {
    _startMs = millis();
    _pauseAccumMs = 0;
    _running = true;
    _lastMillisSnapshot = _startMs;
    _lastShownSeconds = UINT32_MAX;
}

unsigned long WorkoutPage::elapsedMs() const {
    unsigned long now = millis();
    if (!_running) {
        now = _lastMillisSnapshot;
    }
    return (now - _startMs) - _pauseAccumMs;
}

bool WorkoutPage::contains(const UIRect &rect, uint16_t x, uint16_t y) {
    return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
}

void WorkoutPage::togglePause() {
    if (_running) {
        _running = false;
        _lastMillisSnapshot = millis();
    } else {
        unsigned long now = millis();
        _pauseAccumMs += now - _lastMillisSnapshot;
        _running = true;
        _lastMillisSnapshot = now;
    }
}

void WorkoutPage::reset() {
    _startMs = millis();
    _pauseAccumMs = 0;
    _running = true;
    _lastMillisSnapshot = _startMs;
    _lastShownSeconds = UINT32_MAX;
}

void WorkoutPage::draw(const UIRect &bounds) {
    fillBackground(bounds);

    const uint16_t centerX = bounds.x + bounds.w / 2;
    const uint16_t centerY = bounds.y + bounds.h / 2 + 4;
    const int outerRadius = 90;
    const int ringThickness = 18;

    // base ring
    Paint_DrawCircle(centerX, centerY, outerRadius, COLOR_RING_BASE, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    Paint_DrawCircle(centerX, centerY, outerRadius - ringThickness, COLOR_CARD, DOT_PIXEL_1X1, DRAW_FILL_FULL);

    unsigned long elapsed = elapsedMs();
    if (elapsed > SESSION_MS) elapsed = SESSION_MS;
    float progress = static_cast<float>(elapsed) / static_cast<float>(SESSION_MS);
    const float startDeg = 135.0f;
    const float sweepDeg = -270.0f * progress;
    drawArcSegment(centerX, centerY, outerRadius, ringThickness, startDeg, sweepDeg, COLOR_RING_PROGRESS);

    // inner card
    Paint_DrawCircle(centerX, centerY, outerRadius - ringThickness - 4, COLOR_CARD, DOT_PIXEL_1X1, DRAW_FILL_FULL);

    unsigned long remainingMs = (elapsed >= SESSION_MS) ? 0 : (SESSION_MS - elapsed);
    uint32_t secondsRemaining = remainingMs / 1000UL;
    uint8_t minutes = secondsRemaining / 60U;
    uint8_t seconds = secondsRemaining % 60U;

    char timeBuf[6];
    snprintf(timeBuf, sizeof(timeBuf), "%02u:%02u", minutes, seconds);
    drawCenteredText(centerX, centerY - 26, timeBuf, &Font24, COLOR_CARD, COLOR_TEXT_PRIMARY);

    drawCenteredText(centerX, centerY, "Remaining", &Font8, COLOR_CARD, COLOR_TEXT_MUTED);

    // BPM display
    const uint16_t bpm = 112;
    char bpmBuf[8];
    snprintf(bpmBuf, sizeof(bpmBuf), "%u BPM", bpm);
    drawCenteredText(centerX, centerY + 26, bpmBuf, &Font16, COLOR_CARD, COLOR_TEXT_PRIMARY);

    // Buttons inside card
    _pauseButton = UIRect(centerX - 52, centerY + 56, 56, 26);
    _resetButton = UIRect(centerX + 4, centerY + 56, 56, 26);

    uint16_t pauseColor = _running ? COLOR_RING_WARN : COLOR_RING_GOOD;
    Paint_DrawRectangle(_pauseButton.x, _pauseButton.y, _pauseButton.x + _pauseButton.w, _pauseButton.y + _pauseButton.h,
                        pauseColor, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    Paint_DrawRectangle(_resetButton.x, _resetButton.y, _resetButton.x + _resetButton.w, _resetButton.y + _resetButton.h,
                        COLOR_RING_BASE, DOT_PIXEL_1X1, DRAW_FILL_FULL);

    drawCenteredText(centerX - 24, _pauseButton.y + 6, _running ? "Pause" : "Resume", &Font8, pauseColor, COLOR_TEXT_INVERT);
    drawCenteredText(centerX + 24, _resetButton.y + 6, "Reset", &Font8, COLOR_RING_BASE, COLOR_TEXT_PRIMARY);
}

bool WorkoutPage::onTouch(uint16_t x, uint16_t y, uint8_t gesture) {
    if (gesture != CLICK && gesture != DOUBLE_CLICK && gesture != LONG_PRESS) {
        return false;
    }
    if (contains(_pauseButton, x, y)) {
        togglePause();
        return true;
    }
    if (contains(_resetButton, x, y)) {
        reset();
        return true;
    }
    return false;
}

bool WorkoutPage::tick() {
    if (!_running) {
        return false;
    }
    unsigned long elapsed = elapsedMs();
    uint32_t secondsRemaining = ((elapsed >= SESSION_MS) ? 0 : ((SESSION_MS - elapsed) / 1000UL));
    if (secondsRemaining != _lastShownSeconds) {
        _lastShownSeconds = secondsRemaining;
        return true;
    }
    return false;
}

void WorkoutPage::onShown() {
    if (_startMs == 0) {
        begin();
    }
}

void PerformancePage::draw(const UIRect &bounds) {
    fillBackground(bounds);

    const uint16_t cardX = bounds.x + 20;
    const uint16_t cardY = bounds.y + 30;
    const uint16_t cardW = bounds.w - 40;
    const uint16_t cardH = bounds.h - 60;

    drawRoundedCard(cardX, cardY, cardW, cardH, COLOR_CARD);

    Paint_DrawString_EN(cardX + 32, cardY + 18, "Performance", &Font20, COLOR_CARD, COLOR_TEXT_PRIMARY);

    const uint16_t graphTop = cardY + 50;
    const uint16_t graphHeight = 70;
    const uint16_t graphLeft = cardX + 20;
    const uint16_t graphWidth = cardW - 40;

    // baseline grid
    Paint_DrawLine(graphLeft, graphTop + graphHeight, graphLeft + graphWidth, graphTop + graphHeight, COLOR_GRAPH_BASELINE, DOT_PIXEL_1X1, LINE_STYLE_SOLID);
    Paint_DrawLine(graphLeft, graphTop + graphHeight / 2, graphLeft + graphWidth, graphTop + graphHeight / 2, COLOR_GRAPH_BASELINE, DOT_PIXEL_1X1, LINE_STYLE_DOTTED);

    const uint8_t SAMPLE_COUNT = 8;
    const uint8_t sampleValues[SAMPLE_COUNT] = {68, 72, 60, 78, 83, 75, 88, 92};
    const uint8_t maxValue = 100;

    uint16_t prevX = 0;
    uint16_t prevY = 0;
    for (uint8_t i = 0; i < SAMPLE_COUNT; ++i) {
        float t = static_cast<float>(i) / (SAMPLE_COUNT - 1);
        uint16_t x = graphLeft + static_cast<uint16_t>(t * graphWidth);
        uint16_t y = graphTop + graphHeight - static_cast<uint16_t>((sampleValues[i] / static_cast<float>(maxValue)) * graphHeight);
        if (i > 0) {
            Paint_DrawLine(prevX, prevY, x, y, COLOR_GRAPH_LINE, DOT_PIXEL_1X1, LINE_STYLE_SOLID);
        }
        prevX = x;
        prevY = y;
    }

    // Metric badges
    const char *labels[3] = {"VO2 Max", "HRV", "Cadence"};
    const uint16_t badgeColors[3] = {COLOR_RING_PROGRESS, COLOR_RING_GOOD, COLOR_RING_WARN};
    const uint8_t badgeValues[3] = {82, 71, 72};
    uint16_t badgeY = graphTop + graphHeight + 18;

    for (uint8_t i = 0; i < 3; ++i) {
        uint16_t bx = cardX + 28 + i * 70;
        Paint_DrawCircle(bx, badgeY, 22, COLOR_RING_BASE, DOT_PIXEL_1X1, DRAW_FILL_FULL);
        Paint_DrawCircle(bx, badgeY, 18, COLOR_CARD, DOT_PIXEL_1X1, DRAW_FILL_FULL);
        drawArcSegment(bx, badgeY, 22, 6, 90.0f, -360.0f * (badgeValues[i] / 100.0f), badgeColors[i]);
        char valueBuf[6];
        snprintf(valueBuf, sizeof(valueBuf), "%u%%", badgeValues[i]);
    drawCenteredText(bx, badgeY - 7, valueBuf, &Font8, COLOR_CARD, COLOR_TEXT_PRIMARY);
        drawCenteredText(bx, badgeY + 10, labels[i], &Font8, COLOR_CARD, COLOR_TEXT_MUTED);
    }
}

ActivitiesPage::ActivitiesPage()
    : _labels{"Martial Arts", "Yoga", "Cardio", "Meditation"},
      _colors{0xF986, 0x77EF, 0x5FE0, 0xB4B7},
      _selected(0), _rowHeight(40), _listTop(0) {}

void ActivitiesPage::draw(const UIRect &bounds) {
    fillBackground(bounds);

    const uint16_t listX = bounds.x + 24;
    const uint16_t listWidth = bounds.w - 48;

    // Search bar representation
    const uint16_t searchHeight = 28;
    drawRoundedCard(listX, bounds.y + 32, listWidth, searchHeight, COLOR_CARD);
    Paint_DrawString_EN(listX + 10, bounds.y + 38, "Search...", &Font8, COLOR_CARD, COLOR_TEXT_MUTED);

    _listTop = bounds.y + 80;

    for (uint8_t i = 0; i < ITEM_COUNT; ++i) {
        uint16_t rowY = _listTop + i * _rowHeight;
        uint16_t bgColor = (_selected == i) ? COLOR_RING_BASE : COLOR_CARD;
        drawRoundedCard(listX, rowY, listWidth, _rowHeight - 6, bgColor);

        Paint_DrawCircle(listX + 15, rowY + (_rowHeight / 2) - 3, 8, _colors[i], DOT_PIXEL_1X1, DRAW_FILL_FULL);
        Paint_DrawString_EN(listX + 32, rowY + (_rowHeight / 2) - 6, _labels[i], &Font16, bgColor, COLOR_TEXT_PRIMARY);

        Paint_DrawRectangle(listX + listWidth - 24, rowY + (_rowHeight / 2) - 6, listX + listWidth - 10,
                            rowY + (_rowHeight / 2) + 6, COLOR_BG_DARK, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    }
}

bool ActivitiesPage::onTouch(uint16_t x, uint16_t y, uint8_t gesture) {
    if (gesture != CLICK && gesture != DOUBLE_CLICK) {
        return false;
    }
    if (y < _listTop) {
        return false;
    }
    uint16_t relative = y - _listTop;
    uint8_t index = relative / _rowHeight;
    if (index >= ITEM_COUNT) return false;
    if (_selected != index) {
        _selected = index;
        return true;
    }
    return false;
}
