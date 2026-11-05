#pragma once
struct UtilityRowDecoration {
    enum class Tone { Secondary,Positive,Warning };
    bool section=false;
    int percent=-1;
    Tone tone=Tone::Secondary;
};
