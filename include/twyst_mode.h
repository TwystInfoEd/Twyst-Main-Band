#ifndef TWYST_MODE_H
#define TWYST_MODE_H

enum class TwystMode {
    Single,
    Dual,
};

void setTwystMode(TwystMode mode);
TwystMode getTwystMode();

#endif