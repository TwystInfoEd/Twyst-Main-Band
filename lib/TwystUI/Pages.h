#ifndef TWYST_UI_PAGES_H
#define TWYST_UI_PAGES_H

#include "TwystUI.h"

// Lightweight page abstraction for drawing complex full-screen layouts
class UIPage {
public:
    virtual ~UIPage() = default;
    virtual void draw(const UIRect &bounds) = 0;
    virtual bool onTouch(uint16_t x, uint16_t y, uint8_t gesture) { (void)x; (void)y; (void)gesture; return false; }
    virtual bool tick() { return false; }
    virtual void onShown() {}
};

class UIPager : public UIElement {
public:
    UIPager(uint16_t x, uint16_t y, uint16_t w, uint16_t h);

    void addPage(UIPage *page);
    void setLoop(bool loop);
    void setIndex(uint8_t index);
    uint8_t index() const { return _index; }
    uint8_t pageCount() const { return _count; }
    UIPage *currentPage() const;

    void draw() override;
    void onTouch(uint16_t x, uint16_t y, uint8_t gesture) override;

    void tick();

private:
    static constexpr uint8_t MAX_PAGES = 5;
    UIPage *_pages[MAX_PAGES];
    uint8_t _count;
    uint8_t _index;
    bool _loop;
    unsigned long _lastGestureMs;

    void showPage(uint8_t newIndex);
};

// Concrete page implementations
class WorkoutPage : public UIPage {
public:
    WorkoutPage();
    void begin();

    void draw(const UIRect &bounds) override;
    bool onTouch(uint16_t x, uint16_t y, uint8_t gesture) override;
    bool tick() override;
    void onShown() override;

private:
    unsigned long _startMs;
    unsigned long _pauseAccumMs;
    unsigned long _lastMillisSnapshot;
    bool _running;
    static constexpr unsigned long SESSION_MS = 5UL * 60UL * 1000UL;
    UIRect _pauseButton;
    UIRect _resetButton;
    uint32_t _lastShownSeconds;

    unsigned long elapsedMs() const;
    static bool contains(const UIRect &rect, uint16_t x, uint16_t y);
    void togglePause();
    void reset();
};

class PerformancePage : public UIPage {
public:
    void draw(const UIRect &bounds) override;
};

class ActivitiesPage : public UIPage {
public:
    ActivitiesPage();
    void draw(const UIRect &bounds) override;
    bool onTouch(uint16_t x, uint16_t y, uint8_t gesture) override;

private:
    static constexpr uint8_t ITEM_COUNT = 4;
    const char *_labels[ITEM_COUNT];
    uint16_t _colors[ITEM_COUNT];
    int8_t _selected;
    uint16_t _rowHeight;
    uint16_t _listTop;
};

#endif // TWYST_UI_PAGES_H
