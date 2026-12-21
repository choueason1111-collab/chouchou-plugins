#pragma once

#include <JuceHeader.h>

namespace choucp
{
namespace theme
{
inline bool light = false;

inline juce::Colour bg()     { return light ? juce::Colour (0xfff4f1ea) : juce::Colour (0xff101216); }
inline juce::Colour panel()  { return light ? juce::Colour (0xffe8e2d6) : juce::Colour (0xff181b21); }
inline juce::Colour panel2() { return light ? juce::Colour (0xffddd6c8) : juce::Colour (0xff20242c); }
inline juce::Colour grid()   { return light ? juce::Colour (0xffcfc6b6) : juce::Colour (0xff2b313b); }
inline juce::Colour gridHi() { return light ? juce::Colour (0xffb3aa9a) : juce::Colour (0xff3b4350); }
inline juce::Colour text()   { return light ? juce::Colour (0xff1c1a16) : juce::Colour (0xffd0d6e0); }
inline juce::Colour dim()    { return light ? juce::Colour (0xff6a6258) : juce::Colour (0xff7d8795); }
inline juce::Colour accent() { return juce::Colour (0xff5aa9ff); }
inline juce::Colour wave()   { return light ? juce::Colour (0xff1f8a4a) : juce::Colour (0xff6be08a); }
inline juce::Colour orig()   { return light ? juce::Colour (0xff9aa3ad) : juce::Colour (0xff4a5564); }
inline juce::Colour sel()    { return juce::Colour (0x665aa9ff); }
inline juce::Colour point()  { return juce::Colour (0xffffd84d); }
inline juce::Colour clip()   { return juce::Colour (0xffff4d4d); }
inline juce::Colour play()   { return juce::Colour (0xffff8a3d); }
}
}
