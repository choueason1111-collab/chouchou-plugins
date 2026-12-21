#include "InspectorPanel.h"
#include "Theme.h"
#include "PixelOps.h"

namespace choucp
{
void InspectorPanel::refresh()
{
    stats = analyseSelection (proc.document(), 0);
    repaint();
}

void InspectorPanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel());
    auto& doc = proc.document();
    g.setColour (theme::text());
    g.setFont (12.0f);
    int y = 6;
    auto line = [&] (const juce::String& s)
    {
        g.drawText (s, 8, y, getWidth() - 12, 16, juce::Justification::centredLeft);
        y += 16;
    };
    line ("Sample inspector");
    if (! doc.isLoaded()) { line ("No audio"); return; }
    const int i = juce::jlimit (0, doc.getNumSamples() - 1, doc.getCursor());
    const float a = doc.getSample (0, i);
    const float prev = i > 0 ? doc.getSample (0, i - 1) : 0.0f;
    const float next = i + 1 < doc.getNumSamples() ? doc.getSample (0, i + 1) : 0.0f;
    line ("Index  " + juce::String (i));
    line ("Time   " + juce::String (i / juce::jmax (1.0, doc.getSampleRate()), 6) + " s");
    line ("Amp    " + juce::String (a, 6));
    line ("Norm   " + juce::String (juce::jlimit (-1.0f, 1.0f, a), 6));
    line ("Float  " + juce::String (a, 8));
    line ("PCM16  " + juce::String ((int) std::lround (a * 32767.0f)));
    line ("Prev   " + juce::String (prev, 6));
    line ("Next   " + juce::String (next, 6));
    line ("Diff   " + juce::String (a - prev, 6));
    line ("Bits   " + inspectBits (a, rep).substring (0, 34));
    y += 6;
    line ("Selection inspector");
    line ("Count  " + juce::String (stats.count));
    line ("Dur    " + juce::String (stats.duration, 4) + " s");
    line ("Min    " + juce::String (stats.minV, 5) + "  Max " + juce::String (stats.maxV, 5));
    line ("Mean   " + juce::String (stats.mean, 5) + "  RMS " + juce::String (stats.rms, 5));
    line ("Peak   " + juce::String (stats.peak, 5));
    line ("Var    " + juce::String (stats.variance, 5) + "  SD " + juce::String (stats.stddev, 5));
    line ("ZCR    " + juce::String (stats.zeroCross));
    line ("Histogram");
    auto hist = juce::Rectangle<int> (8, y, getWidth() - 16, 48);
    g.setColour (theme::panel2());
    g.fillRect (hist);
    int mx = 1;
    for (int b : stats.histogram) mx = juce::jmax (mx, b);
    g.setColour (theme::accent());
    if (! stats.histogram.empty())
    {
        const float bw = (float) hist.getWidth() / (float) stats.histogram.size();
        for (int b = 0; b < (int) stats.histogram.size(); ++b)
        {
            const float h = (float) stats.histogram[(size_t) b] / (float) mx * (float) hist.getHeight();
            g.fillRect ((float) hist.getX() + b * bw, (float) hist.getBottom() - h, juce::jmax (1.0f, bw - 1.0f), h);
        }
    }
}
}
