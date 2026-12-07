/*
  Renders the chouchouDelay editor offscreen and checks the echo page open/close flow.
  Writes PNGs to the given folder (default: next to the binary):
    editor_main.png, editor_echo_page.png, editor_after_close.png
*/

#include "PluginEditor.h"
#include <iostream>

namespace
{
    using Proc = ChouchouDelayAudioProcessor;
    int gFails = 0;

    void expect (bool ok, const std::string& name, const std::string& detail = {})
    {
        std::cout << (ok ? "  PASS  " : "  FAIL  ") << name << (detail.empty() ? "" : "  (" + detail + ")") << "\n";
        if (! ok) ++gFails;
    }

    template <typename T>
    std::vector<T*> findAll (juce::Component& root)
    {
        std::vector<T*> out;
        for (auto* c : root.getChildren())
        {
            if (auto* t = dynamic_cast<T*> (c))
                out.push_back (t);
            auto sub = findAll<T> (*c);
            out.insert (out.end(), sub.begin(), sub.end());
        }
        return out;
    }

    void savePng (juce::Component& c, const juce::File& f)
    {
        auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::cout << "        wrote " << f.getFullPathName() << "\n";
    }

    void setParam (Proc& p, const juce::String& id, float value)
    {
        if (auto* param = p.getAPVTS().getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    }

    std::vector<juce::Slider*> visibleSliders (juce::Component& root)
    {
        std::vector<juce::Slider*> out;
        for (auto* c : findAll<juce::Slider> (root))
            if (c->isVisible()) out.push_back (c);
        return out;
    }

    void pump (int ms)
    {
        // Runs the message loop so timers and async callbacks of the editor really fire.
        juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
    }

    float raw (Proc& p, const juce::String& id)
    {
        return p.getAPVTS().getRawParameterValue (id)->load();
    }

    bool near (float a, float b, float tol = 0.02f) { return std::abs (a - b) <= tol; }

    void userSets (Proc& p, const juce::String& id, float value)
    {
        // What a knob drag does: a gesture around the change.
        if (auto* param = p.getAPVTS().getParameter (id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (value));
            param->endChangeGesture();
        }
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto outDir = argc > 1 ? juce::File (juce::String (argv[1]))
                                 : juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();

    outDir.createDirectory();

    Proc proc;
    setParam (proc, "echoCount", 12.0f);
    setParam (proc, "decay", 4.0f);
    setParam (proc, "mix", 60.0f);
    setParam (proc, Proc::idPitch (2), 12.0f);
    setParam (proc, Proc::idPitch (4), -7.0f);
    setParam (proc, Proc::idFine (4), -25.0f);
    setParam (proc, Proc::idLevel (3), -12.0f);
    setParam (proc, Proc::idOffset (3), 1.0f);
    setParam (proc, Proc::idOn (6), 0.0f);
    setParam (proc, Proc::idPitch (9), 5.0f);
    proc.prepareToPlay (48000.0, 512);

    std::cout << "\n=== chouchouDelay editor snapshot ===\n";

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (1200, 760);
    pump (100);

    // Host automation of Interval must not rewrite the per-echo Times ...
    setParam (proc, "interval", 0.3f);
    pump (150);
    expect (near (raw (proc, Proc::idTimeMs (3)), 750.0f, 0.5f), "Interval changed by automation leaves echo Times alone");
    // ... but turning the knob (a user gesture) spaces every echo at n x Interval.
    userSets (proc, "interval", 0.3f);
    pump (150);
    expect (near (raw (proc, Proc::idTimeMs (1)), 300.0f, 0.5f) && near (raw (proc, Proc::idTimeMs (3)), 900.0f, 0.5f)
                && near (raw (proc, Proc::idTimeMs (12)), 3600.0f, 0.5f),
            "Turning Interval sets echo Times to n x Interval");

    auto cells = findAll<chouchou_delay_ui::EchoCell> (*ed);
    auto pages = findAll<chouchou_delay_ui::EchoPage> (*ed);
    expect (cells.size() == 32, "32 echo cells present");
    expect (pages.size() == 1 && ! pages[0]->isVisible(), "Echo page exists and starts hidden");

    bool overlap = false;
    for (size_t i = 0; i < cells.size(); ++i)
        for (size_t j = i + 1; j < cells.size(); ++j)
            if (cells[i]->getBounds().intersects (cells[j]->getBounds())) overlap = true;
    expect (! overlap, "Echo cells do not overlap");

    bool allInside = true;
    for (auto* c : ed->getChildren())
        if (c->isVisible() && ! ed->getLocalBounds().contains (c->getBounds())) allInside = false;
    expect (allInside, "All visible components inside the editor at 1200x760");

    auto combos = findAll<juce::ComboBox> (*ed);
    bool tempoChoices = false;
    bool emptyCombo = false;
    for (auto* box : combos)
    {
        if (box->getNumItems() == 0 || box->getText() == "(no choices)") emptyCombo = true;
        if (box->getNumItems() == 3 && box->getItemText (0) == "Manual" && box->getItemText (2) == "Tap")
            tempoChoices = true;
    }
    expect (tempoChoices, "Tempo menu offers Manual, Real-time and Tap");
    expect (! emptyCombo, "No combo is empty");

    savePng (*ed, outDir.getChildFile ("editor_main.png"));

    if (cells.size() == 32 && pages.size() == 1)
    {
        auto* page = pages[0];
        cells[2]->onOpen (3);
        pump (100);
        expect (page->isVisible() && page->getEcho() == 3, "Clicking cell 3 opens the Echo 3 page");

        auto closeButtons = findAll<chouchou_delay_ui::CloseButton> (*page);
        expect (closeButtons.size() == 1 && closeButtons[0]->isVisible() && closeButtons[0]->getWidth() > 20,
                "Echo page has a visible X close button");

        auto labels = findAll<juce::Label> (*page);
        bool offsetText = false;
        for (auto* l : labels)
            if (l->getText().contains ("Time 900.0 ms") && l->getText().contains ("+1.0%")
                && l->getText().contains ("43632 smp")) offsetText = true;
        expect (offsetText, "Readout shows Time 900 ms with +1.0% offset = 43632 smp");

        auto pageCombos = findAll<juce::ComboBox> (*page);
        bool rhythmOk = false;
        for (auto* box : pageCombos)
            if (box->getNumItems() == 6 && box->getItemText (0) == "Half" && box->getItemText (5) == "64th")
                rhythmOk = true;
        expect (rhythmOk, "Each echo offers half note through 64th");

        bool tupletOk = false;
        for (auto* box : pageCombos)
            if (box->getNumItems() == 5 && box->getItemText (1) == "Triplet" && box->getItemText (2) == "Quintuplet")
                tupletOk = true;
        expect (tupletOk, "Each echo can choose a triplet, quintuplet, sextuplet or septuplet");

        auto pageSliders = visibleSliders (*page);
        bool sliderOverlap = false;
        for (size_t i = 0; i < pageSliders.size(); ++i)
            for (size_t j = i + 1; j < pageSliders.size(); ++j)
                if (pageSliders[i]->getBounds().intersects (pageSliders[j]->getBounds()))
                    sliderOverlap = true;
        expect (pageSliders.size() >= 6 && ! sliderOverlap, "Echo page knobs, including Pan and Nombre, do not overlap");

        bool pageInside = true;
        for (auto* c : page->getChildren())
            if (c->isVisible() && ! page->getLocalBounds().contains (c->getBounds()))
                pageInside = false;
        expect (pageInside, "Echo page controls stay inside the window");

        savePng (*ed, outDir.getChildFile ("editor_echo_page.png"));

        auto buttons = findAll<juce::TextButton> (*page);
        for (auto* b : buttons)
            if (b->getButtonText() == ">") b->onClick();
        pump (50);
        expect (page->isVisible() && page->getEcho() == 4, "Next arrow steps to Echo 4 without closing");

        if (! closeButtons.empty())
            closeButtons[0]->onClick();
        pump (50);
        expect (! page->isVisible(), "X button closes the page");

        cells[0]->onOpen (1);
        pump (50);
        page->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
        pump (50);
        expect (! page->isVisible(), "Esc closes the page");

        savePng (*ed, outDir.getChildFile ("editor_after_close.png"));

        setParam (proc, "tempoMode", 2.0f);
        setParam (proc, "echoCount", 7.0f);
        setParam (proc, Proc::idRhythm (1), 1.0f);
        setParam (proc, Proc::idRhythmCount (1), 1.0f);
        setParam (proc, Proc::idRhythm (2), 2.0f);
        setParam (proc, Proc::idRhythmCount (2), 2.0f);
        setParam (proc, Proc::idRhythm (3), 2.0f);
        setParam (proc, Proc::idRhythmCount (3), 3.0f);
        pump (80);
        savePng (*ed, outDir.getChildFile ("editor_tempo.png"));
    }

    // ---- every control of the main window --------------------------------------------------
    if (cells.size() == 32 && pages.size() == 1)
    {
        setParam (proc, "tempoMode", 0.0f);
        pump (80);
        auto top = findAll<juce::Slider> (*ed);
        expect (top.size() >= 14, "main window and page sliders found");
        if (top.size() >= 14)
        {
            top[0]->setValue (9.0, juce::sendNotificationSync);
            expect (near (raw (proc, "echoCount"), 9.0f), "Echo Count knob");
            top[2]->setValue (5.0, juce::sendNotificationSync);
            expect (near (raw (proc, "decay"), 5.0f, 0.05f), "Decay knob");
            top[3]->setValue (25.0, juce::sendNotificationSync);
            expect (near (raw (proc, "mix"), 25.0f, 0.2f), "Mix knob");
        }

        auto topCombos = findAll<juce::ComboBox> (*ed);
        juce::ComboBox* tempoBox = nullptr;
        for (auto* b : topCombos)
            if (b->getNumItems() == 3 && b->getItemText (0) == "Manual") tempoBox = b;
        if (tempoBox != nullptr)
        {
            tempoBox->setSelectedItemIndex (1, juce::sendNotificationSync);
            expect (proc.getTempoMode() == 1, "Tempo menu: Real-time");
            tempoBox->setSelectedItemIndex (0, juce::sendNotificationSync);
            expect (proc.getTempoMode() == 0, "Tempo menu: Manual");
        }

        auto topButtons = findAll<juce::TextButton> (*ed);
        juce::TextButton* tap = nullptr;
        juce::TextButton* unit = nullptr;
        for (auto* b : topButtons)
        {
            if (b->getButtonText() == "Tap" && b->getParentComponent() == ed.get()) tap = b;
            if (b->getButtonText().startsWith ("unit")) unit = b;
        }
        if (tap != nullptr)
        {
            tap->onClick();
            pump (80);
            expect (proc.getTempoMode() == 2, "Global Tap button switches to Tap mode");
            setParam (proc, "tempoMode", 0.0f);
        }
        else
            expect (false, "Global Tap button exists");
        if (unit != nullptr)
        {
            const auto before = unit->getButtonText();
            unit->onClick();
            pump (50);
            expect (unit->getButtonText() != before, "Interval unit button toggles ms / samples");
            unit->onClick();
            pump (50);
            expect (unit->getButtonText() == before, "Interval unit button toggles back");
        }
        else
            expect (false, "Interval unit button exists");

        // cell on/off toggles
        auto cellToggles = findAll<juce::ToggleButton> (*cells[7]);
        if (! cellToggles.empty())
        {
            const float was = raw (proc, Proc::idOn (8));
            cellToggles[0]->setToggleState (was < 0.5f, juce::sendNotificationSync);
            expect ((raw (proc, Proc::idOn (8)) > 0.5f) != (was > 0.5f), "Echo cell On button toggles the echo");
            cellToggles[0]->setToggleState (was > 0.5f, juce::sendNotificationSync);
        }

        // every control of the echo page, on echo 5
        cells[4]->onOpen (5);
        pump (100);
        auto ps = visibleSliders (*pages[0]);
        auto pc = findAll<juce::ComboBox> (*pages[0]);
        auto pt = findAll<juce::ToggleButton> (*pages[0]);
        auto pb = findAll<juce::TextButton> (*pages[0]);
        expect (ps.size() == 10 && pc.size() == 2, "Echo page has 10 knobs and 2 menus");
        if (ps.size() == 10 && pc.size() == 2)
        {
            const std::pair<const char*, double> knobs[] = {
                { "timeMs", 432.0 }, { "fb", 0.42 }, { "level", -9.0 }, { "pan", 0.5 }, { "hp", 250.0 },
                { "lp", 8000.0 }, { "pitch", 7.0 }, { "fine", -30.0 }, { "offset", 12.5 }, { "rhythmN", 6.0 } };
            for (size_t i = 0; i < 10; ++i)
            {
                ps[i]->setValue (knobs[i].second, juce::sendNotificationSync);
                const auto id = juce::String (knobs[i].first) + "5";
                const float tol = std::abs (knobs[i].second) > 1000.0 ? 20.0f : (std::abs (knobs[i].second) > 100.0 ? 1.0f : 0.06f);
                expect (near (raw (proc, id), (float) knobs[i].second, tol),
                        "Echo page knob " + std::string (knobs[i].first) + " -> parameter",
                        std::to_string (raw (proc, id)));
            }
            pc[0]->setSelectedItemIndex (3, juce::sendNotificationSync);
            expect (proc.getEchoRhythm (5) == 3, "Echo page Rhythm menu");
            pc[1]->setSelectedItemIndex (2, juce::sendNotificationSync);
            expect (proc.getEchoTuplet (5) == 2, "Echo page Tuplet menu");
        }
        if (! pt.empty())
        {
            pt[0]->setToggleState (false, juce::sendNotificationSync);
            expect (! proc.isEchoOn (5), "Echo page On button switches the echo off");
            pt[0]->setToggleState (true, juce::sendNotificationSync);
            expect (proc.isEchoOn (5), "Echo page On button switches it back on");
        }
        juce::TextButton* pageTap = nullptr;
        juce::TextButton* prev = nullptr;
        for (auto* b : pb)
        {
            if (b->getButtonText() == "Tap") pageTap = b;
            if (b->getButtonText() == "<") prev = b;
        }
        if (pageTap != nullptr)
        {
            pageTap->onClick();
            expect (true, "Echo page Tap button clicks without trouble");
        }
        if (prev != nullptr)
        {
            prev->onClick();
            pump (50);
            expect (pages[0]->getEcho() == 4, "Previous arrow steps back to Echo 4");
        }
        pages[0]->close();
        pump (50);

        // the page controls follow a different echo (attachments rebuilt)
        setParam (proc, Proc::idTimeMs (6), 321.0f);
        cells[5]->onOpen (6);
        pump (80);
        auto ps2 = visibleSliders (*pages[0]);
        expect (ps2.size() == 10 && near ((float) ps2[0]->getValue(), 321.0f, 1.0f), "Opening another echo shows its own Time");
        pages[0]->close();
        pump (50);
    }

    // ---- FX tab of the echo page ----------------------------------------------------------------
    if (cells.size() == 32 && pages.size() == 1)
    {
        auto* page = pages[0];
        cells[2]->onOpen (3);
        pump (80);
        juce::TextButton* fxTab = nullptr;
        juce::TextButton* delayTab = nullptr;
        for (auto* b : findAll<juce::TextButton> (*page))
        {
            if (b->getButtonText().startsWith ("FX")) fxTab = b;
            if (b->getButtonText() == "Delay") delayTab = b;
        }
        expect (fxTab != nullptr && delayTab != nullptr, "Echo page has Delay and FX tabs");
        if (fxTab != nullptr && delayTab != nullptr)
        {
            auto sliders = findAll<juce::Slider> (*page);
            const bool delayVisibleBefore = sliders.size() >= 10 && sliders[0]->isVisible();
            fxTab->onClick();
            pump (80);
            int visibleKnobs = 0;
            for (auto* sl : sliders) if (sl->isVisible()) ++visibleKnobs;
            expect (delayVisibleBefore && visibleKnobs == 14 && ! sliders[0]->isVisible(),
                    "FX tab shows the 14 Gate/Comp knobs and hides the delay knobs", std::to_string (visibleKnobs));

            bool overlap = false;
            std::vector<juce::Slider*> vis;
            for (auto* sl : sliders) if (sl->isVisible()) vis.push_back (sl);
            for (size_t i = 0; i < vis.size(); ++i)
                for (size_t j = i + 1; j < vis.size(); ++j)
                    if (vis[i]->getBounds().intersects (vis[j]->getBounds())) overlap = true;
            expect (! overlap, "FX knobs do not overlap");
            bool inside = true;
            for (auto* c : page->getChildren())
                if (c->isVisible() && ! page->getLocalBounds().contains (c->getBounds())) inside = false;
            expect (inside, "FX tab controls stay inside the window");
            savePng (*ed, outDir.getChildFile ("editor_fx_tab.png"));

            // Gate / Comp / Insert controls
            auto toggles = findAll<juce::ToggleButton> (*page);
            auto find = [&] (const juce::String& text) -> juce::ToggleButton*
            {
                for (auto* t : toggles) if (t->getButtonText() == text) return t;
                return nullptr;
            };
            auto* gateOn = find ("Gate on this echo");
            auto* compOn = find ("Comp on this echo");
            auto* bypass = find ("Bypass");
            expect (gateOn != nullptr && compOn != nullptr && bypass != nullptr, "FX tab has Gate, Comp and Bypass switches");
            if (gateOn != nullptr)
            {
                gateOn->setToggleState (true, juce::sendNotificationSync);
                expect (proc.isEchoGateOn (3), "Gate switch controls the echo's Gate");
                gateOn->setToggleState (false, juce::sendNotificationSync);
                expect (! proc.isEchoGateOn (3), "Gate switch off");
            }
            if (compOn != nullptr)
            {
                compOn->setToggleState (true, juce::sendNotificationSync);
                expect (proc.isEchoCompOn (3), "Comp switch controls the echo's Comp");
                compOn->setToggleState (false, juce::sendNotificationSync);
            }
            if (bypass != nullptr)
            {
                bypass->setToggleState (true, juce::sendNotificationSync);
                expect (raw (proc, Proc::idInsBypass (3)) > 0.5f, "Insert bypass switch");
                bypass->setToggleState (false, juce::sendNotificationSync);
            }
            int ag = 0;
            for (auto* t : toggles)
                if (t->getButtonText() == "Auto Gain")
                {
                    const bool isGate = ag == 0;
                    ++ag;
                    t->setToggleState (true, juce::sendNotificationSync);
                    expect (raw (proc, isGate ? "gateAutoGain" : "compAutoGain") > 0.5f,
                            isGate ? "Gate Auto Gain switch" : "Comp Auto Gain switch");
                    t->setToggleState (false, juce::sendNotificationSync);
                }
            // knobs map to their parameters
            const char* ids[14] = { "gateAmt", "gateThresh", "gateAtk", "gateRel", "gateMix", "gateMakeup",
                                    "compLowThresh", "compUpRatio", "compHighThresh", "compDownRatio",
                                    "compGrAtk", "compGrRel", "compMix", "compMakeup" };
            std::vector<juce::Slider*> fxs;
            for (auto* sl : sliders) if (sl->isVisible()) fxs.push_back (sl);
            if (fxs.size() == 14)
                for (size_t i = 0; i < 14; ++i)
                {
                    auto* param = proc.getAPVTS().getParameter (ids[i]);
                    const float target = param->convertFrom0to1 (0.37f);
                    fxs[i]->setValue (target, juce::sendNotificationSync);
                    expect (std::abs (raw (proc, ids[i]) - target) <= 0.02f * std::max (1.0f, std::abs (target)),
                            std::string ("FX knob ") + ids[i], std::to_string (raw (proc, ids[i])));
                }
            int insertButtons = 0;
            for (auto* b : findAll<juce::TextButton> (*page))
                if (b->isVisible() && (b->getButtonText() == "Insert..." || b->getButtonText() == "Clear" || b->getButtonText() == "Open UI"))
                    ++insertButtons;
            expect (insertButtons == 3, "Insert Load / Clear / Open UI buttons are present");

            // the cell shows a G marker while Gate is on
            setParam (proc, Proc::idGateOn (3), 1.0f);
            pump (80);
            savePng (*ed, outDir.getChildFile ("editor_fx_tab_gate_on.png"));
            setParam (proc, Proc::idGateOn (3), 0.0f);

            delayTab->onClick();
            pump (80);
            expect (sliders[0]->isVisible(), "Delay tab brings the delay knobs back");
        }
        page->close();
        pump (50);
    }

    ed->setSize (1000, 660);
    pump (50);
    bool minInside = true;
    for (auto* c : ed->getChildren())
        if (c->isVisible() && ! ed->getLocalBounds().contains (c->getBounds())) minInside = false;
    expect (minInside, "Layout fits at minimum size 1000x660");
    savePng (*ed, outDir.getChildFile ("editor_min_size.png"));

    ed.reset();
    proc.releaseResources();
    std::cout << "\n=== Result: " << (gFails == 0 ? "ALL PASS" : "FAILURES") << " (" << gFails << " failed) ===\n\n";
    return gFails == 0 ? 0 : 1;
}
