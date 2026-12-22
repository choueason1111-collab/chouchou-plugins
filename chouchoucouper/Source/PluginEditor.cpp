#include "PluginEditor.h"
#include "Theme.h"
#include "PixelOps.h"

using namespace choucp;

void ChouchouCouperEditor::HistoryModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    const auto& hist = proc.document().getHistory();
    if (row < 0 || row >= (int) hist.size()) return;
    g.fillAll (selected || row < proc.document().historyPosition() ? theme::panel2() : theme::panel());
    g.setColour (row < proc.document().historyPosition() ? theme::text() : theme::dim());
    g.setFont (12.0f);
    g.drawText (juce::String (row + 1) + "  " + hist[(size_t) row].name, 6, 0, w - 8, h, juce::Justification::centredLeft);
}

void ChouchouCouperEditor::SeqModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    auto& steps = proc.sequencer().steps;
    if (row < 0 || row >= (int) steps.size()) return;
    g.fillAll (selected ? theme::panel2() : theme::panel());
    g.setColour (steps[(size_t) row].enabled ? theme::text() : theme::dim());
    g.setFont (12.0f);
    g.drawText (juce::String (row + 1) + "  " + steps[(size_t) row].name + (steps[(size_t) row].enabled ? "" : " (off)"),
                6, 0, w - 8, h, juce::Justification::centredLeft);
}

static void styleEditor (juce::TextEditor& e)
{
    e.setColour (juce::TextEditor::backgroundColourId, theme::panel2());
    e.setColour (juce::TextEditor::textColourId, theme::text());
}

ChouchouCouperEditor::ChouchouCouperEditor (ChouchouCouperAudioProcessor& p)
    : AudioProcessorEditor (p), AudioProcessorEditorARAExtension (&p), proc (p), wave (p), inspector (p),
      historyModel (p), seqModel (p)
{
    setSize (1400, 820);
    setResizable (true, true);
    setResizeLimits (1000, 640, 2800, 1800);

    title.setText (juce::String::fromUTF8 ("chouchoucouper  ·  Audio Pixel Editor"), juce::dontSendNotification);
    title.setColour (juce::Label::textColourId, theme::text());
    title.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    addAndMakeVisible (title);
    status.setColour (juce::Label::textColourId, theme::dim());
    addAndMakeVisible (status);

    formula.setText ("x[n] * a");
    script.setText ("a[n] = x[n]-x[n-1]\nb[n] = abs(a[n])\ny[n] = b[n] * if(z[n] == 0, 1, z[n])");
    script.setMultiLine (true);
    paramA.setText ("1.0"); paramB.setText ("0.5"); paramWin.setText ("512"); paramSeed.setText ("1"); paramRadius.setText ("2");
    indexBox.setText ("0"); valueBox.setText ("0"); timeBox.setText ("0 0.1"); ampMin.setText ("-1"); ampMax.setText ("1"); zoomBox.setText ("64");
    gotoBox.setTextToShowWhenEmpty ("Go to (G)  1:02.5  48000", theme::dim());
    gotoBox.setTooltip ("Go to a position (G): samples (48000), seconds (2.5 or 2.5s), ms (120ms), m:ss.mmm, h:mm:ss, relative (+100, -0.5s)");
    for (auto* e : { &formula, &script, &paramA, &paramB, &paramWin, &paramSeed, &paramRadius, &indexBox, &valueBox, &timeBox, &ampMin, &ampMax, &zoomBox, &gotoBox })
    {
        styleEditor (*e);
        addAndMakeVisible (*e);
    }
    formulaLabel.setText ("formula / a b win seed r", juce::dontSendNotification);
    formulaLabel.setColour (juce::Label::textColourId, theme::dim());
    addAndMakeVisible (formulaLabel);

    auto addCombo = [this] (juce::ComboBox& c)
    {
        c.setColour (juce::ComboBox::backgroundColourId, theme::panel2());
        c.setColour (juce::ComboBox::textColourId, theme::text());
        addAndMakeVisible (c);
    };
    addCombo (category); addCombo (operation); addCombo (channelView); addCombo (snapMode);
    addCombo (rulerMode); addCombo (deleteMode); addCombo (numericRep); addCombo (boundary); addCombo (logicMode); addCombo (featurePreset);
    addCombo (zoomPreset); addCombo (followMode); addCombo (ampScale);

    zoomPreset.addItemList ({ "Samples (16 px)", "1 smp / px", "10 ms", "100 ms", "1 s", "10 s", "1 min", "Selection", "Whole file" }, 1);
    zoomPreset.setTextWhenNothingSelected ("Zoom");
    zoomPreset.setTooltip ("Zoom presets. Alt+1..5 recalls and Cmd+Alt+1..5 stores your own zoom memories.");
    zoomPreset.onChange = [this]
    {
        switch (zoomPreset.getSelectedId())
        {
            case 1: wave.zoomToSample(); break;
            case 2: wave.zoomToCursor(); break;
            case 3: wave.zoomToDuration (0.01); break;
            case 4: wave.zoomToDuration (0.1); break;
            case 5: wave.zoomToDuration (1.0); break;
            case 6: wave.zoomToDuration (10.0); break;
            case 7: wave.zoomToDuration (60.0); break;
            case 8: wave.zoomToSelection(); break;
            case 9: wave.zoomToFit(); break;
            default: return;
        }
        zoomPreset.setSelectedId (0, juce::dontSendNotification);
        wave.grabKeyboardFocus();
    };
    followMode.addItemList ({ "Follow off", "Follow page", "Follow scroll" }, 1);
    followMode.setSelectedId (1, juce::dontSendNotification);
    followMode.setTooltip ("Auto-scroll with the playhead, DAW or plugin (F cycles)");
    followMode.onChange = [this]
    {
        wave.setFollowMode ((FollowMode) juce::jmax (0, followMode.getSelectedItemIndex()));
        wave.grabKeyboardFocus();
    };
    ampScale.addItemList ({ "Lin", "dB", "%", "int16" }, 1);
    ampScale.setSelectedId (1, juce::dontSendNotification);
    ampScale.setTooltip ("Units of the amplitude ruler: linear, dB, percent, 16-bit values");
    ampScale.onChange = [this]
    {
        wave.setAmpScale ((AmpScale) juce::jmax (0, ampScale.getSelectedItemIndex()));
        wave.grabKeyboardFocus();
    };

    juce::StringArray cats;
    for (const auto& op : opCatalog())
        cats.addIfNotAlreadyThere (op.category);
    category.addItemList (cats, 1);
    category.setSelectedItemIndex (0, juce::dontSendNotification);
    category.onChange = [this] { rebuildOpList(); };
    rebuildOpList();
    operation.onChange = [this]
    {
        const int id = operation.getSelectedId();
        int k = 0;
        const auto cat = category.getText();
        for (const auto& op : opCatalog())
            if (cat == op.category)
            {
                if (++k == id) { formula.setText (op.defaultFormula); break; }
            }
    };

    channelView.addItemList ({ "Overlay", "Split", "Left", "Right", "Mid", "Side" }, 1);
    channelView.setSelectedItemIndex (0);
    channelView.onChange = [this] { wave.setChannelView ((ChannelView) channelView.getSelectedItemIndex()); };
    snapMode.addItemList ({ "Snap none", "Snap sample", "Snap zero", "Snap grid", "Snap beat" }, 1);
    snapMode.setSelectedItemIndex (1);
    snapMode.onChange = [this] { wave.setSnap ((SnapMode) snapMode.getSelectedItemIndex()); };
    rulerMode.addItemList ({ "Time ruler", "Index ruler", "Bars ruler", "Timeline ruler" }, 1);
    rulerMode.setSelectedItemIndex (0);
    rulerMode.setTooltip ("Time = file time, Index = samples, Bars = DAW bars|beats|ticks, Timeline = DAW time");
    rulerMode.onChange = [this] { wave.setRulerMode ((RulerMode) juce::jmax (0, rulerMode.getSelectedItemIndex())); };
    deleteMode.addItemList ({ "Delete: zero", "Delete: remove", "Delete: interp" }, 1);
    deleteMode.setSelectedItemIndex (0);
    numericRep.addItemList ({ "Float32", "Float64", "PCM16", "PCM24", "PCM32" }, 1);
    numericRep.setSelectedItemIndex (2);
    numericRep.onChange = [this] { inspector.setRep ((NumericRep) numericRep.getSelectedItemIndex()); };
    boundary.addItemList ({ "Bound clamp", "Bound wrap", "Bound zero" }, 1);
    boundary.setSelectedItemIndex (0);
    logicMode.addItemList ({ "Replace", "AND", "OR", "NOT" }, 1);
    logicMode.setSelectedItemIndex (0);
    featurePreset.addItemList ({ "Peaks 0.8", "Silence 0.02", "RMS 0.1", "ZCR 0.2", "Slope 0.05" }, 1);
    featurePreset.onChange = [this]
    {
        const int i = featurePreset.getSelectedItemIndex();
        if (i == 0) { paramA.setText ("0.8"); category.setText ("Select"); rebuildOpList(); operation.setText ("Peaks"); }
        if (i == 1) { paramB.setText ("0.02"); category.setText ("Select"); rebuildOpList(); }
        if (i == 2) paramA.setText ("0.1");
        if (i == 3) paramA.setText ("0.2");
        if (i == 4) { paramA.setText ("0.05"); formula.setText ("abs(x[n]-x[n-1]) > a"); }
    };

    for (auto* t : { &stereoLink, &crossfade, &zeroCross, &showInspector, &showOps, &lightTheme })
    {
        t->setColour (juce::ToggleButton::textColourId, theme::text());
        addAndMakeVisible (*t);
    }
    stereoLink.setToggleState (true, juce::dontSendNotification);
    showInspector.setToggleState (true, juce::dontSendNotification);
    showOps.setToggleState (true, juce::dontSendNotification);
    stereoLink.onClick = [this] { proc.setStereoLink (stereoLink.getToggleState()); };
    showInspector.onClick = [this] { inspectorVisible = showInspector.getToggleState(); resized(); };
    showOps.onClick = [this] { opsVisible = showOps.getToggleState(); resized(); };
    lightTheme.onClick = [this] { theme::light = lightTheme.getToggleState(); applyUiColours(); repaint(); wave.repaint(); inspector.repaint(); };
    for (auto* t : { &stereoLink, &crossfade, &zeroCross, &showInspector, &showOps, &lightTheme })
        t->setWantsKeyboardFocus (false);

    history.setModel (&historyModel);
    seqList.setModel (&seqModel);
    history.setColour (juce::ListBox::backgroundColourId, theme::panel());
    seqList.setColour (juce::ListBox::backgroundColourId, theme::panel());
    addAndMakeVisible (history);
    addAndMakeVisible (seqList);
    addAndMakeVisible (wave);
    addAndMakeVisible (inspector);
    wave.onHover = [this]
    {
        status.setText (proc.document().getName()
            + "  " + juce::String (proc.document().getNumSamples()) + " samples  "
            + juce::String (proc.document().getSampleRate(), 0) + " Hz  n=" + juce::String (wave.hoverIndex())
            + (proc.document().hasZ() ? "  Z=" + proc.document().zName() : juce::String())
            + (proc.isBoundToAra() ? "  ARA" : "  file/preview"), juce::dontSendNotification);
        refreshInspector();
    };
    wave.onEdit = [this] { afterEdit(); };
    wave.onViewChanged = [this] { syncNavControls(); };
    wave.onToolChanged = [this] { syncToolButtons(); };
    wave.onGoToRequest = [this] { gotoBox.grabKeyboardFocus(); gotoBox.selectAll(); };
    gotoBox.onReturnKey = [this]
    {
        if (wave.goTo (gotoBox.getText()))
        {
            refreshInspector();
            wave.grabKeyboardFocus();
        }
        else status.setText ("Go to: unknown position format (try 48000, 2.5, 2.5s, 120ms, 1:02.5, +100)", juce::dontSendNotification);
    };
    gotoBox.onEscapeKey = [this] { wave.grabKeyboardFocus(); };

    applyUiColours();

    auto bind = [this] (juce::TextButton& b, std::function<void()> fn)
    {
        b.onClick = std::move (fn);
        b.setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    };

    bind (loadBtn, [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load audio", juce::File(), "*.wav;*.aiff;*.flac;*.mp3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile()) { proc.loadAudioFile (fc.getResult()); wave.zoomToFit(); afterEdit(); }
                              });
    });
    bind (loadZBtn, [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load Z signal", juce::File(), "*.wav;*.aiff;*.flac;*.mp3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile()) proc.loadZFile (fc.getResult());
                              });
    });
    bind (exportBtn, [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Export WAV", juce::File(), "*.wav");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f != juce::File())
                                  {
                                      if (! f.hasFileExtension ("wav")) f = f.withFileExtension ("wav");
                                      proc.exportAudioFile (f);
                                  }
                              });
    });
    bind (fitBtn, [this] { wave.zoomToFit(); });
    bind (zinBtn, [this] { wave.zoomInH(); });
    bind (zoutBtn, [this] { wave.zoomOutH(); });
    bind (vinBtn, [this] { wave.zoomInV(); });
    bind (voutBtn, [this] { wave.zoomOutV(); });
    bind (fitSelBtn, [this] { wave.zoomToSelection(); });
    bind (fitAmpBtn, [this] { wave.fitAmplitude(); });
    bind (centerAmpBtn, [this] { wave.centerAmplitude(); });
    bind (zoomCurBtn, [this] { wave.zoomToCursor(); });
    bind (undoBtn, [this] { proc.preview().cancel (proc.document()); proc.document().undo(); afterEdit(); });
    bind (redoBtn, [this] { proc.document().redo(); afterEdit(); });
    bind (commitBtn, [this] { proc.document().commit(); afterEdit(); });
    bind (revertBtn, [this] { proc.document().revert(); afterEdit(); });
    bind (previewBtn, [this] { runPreview(); });
    bind (applyBtn, [this] { runApply(); });
    bind (cancelBtn, [this] { runCancel(); });

    const char* toolNames[] = { "Select", "Point", "Draw", "Drag", "Hand", "Zoom", "MultiPt", "Move", "Brush", "Erase", "MultiR", "NonCont" };
    const Tool tools[] = { Tool::Select, Tool::Point, Tool::Draw, Tool::Drag, Tool::Hand, Tool::Zoom, Tool::MultiPoint, Tool::Move,
                           Tool::Brush, Tool::Erase, Tool::MultiRange, Tool::NonContig };
    for (int i = 0; i < (int) std::size (tools); ++i)
    {
        auto* b = toolBtns.add (new juce::TextButton (toolNames[i]));
        toolIds.push_back (tools[i]);
        b->onClick = [this, t = tools[i]] { wave.setTool (t); syncToolButtons(); wave.grabKeyboardFocus(); };
        if (tools[i] == Tool::Hand) b->setTooltip ("Hand (H): drag to move the view in time and amplitude");
        if (tools[i] == Tool::Zoom) b->setTooltip ("Zoom (Q): click = zoom in, Alt-click = zoom out, drag = zoom to box");
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }
    syncToolButtons();

    bind (helpBtn, [this] { showShortcutHelp(); });

    bind (startBtn, [this] { proc.returnToStart(); });
    bind (playBtn, [this]
    {
        if (! proc.play()) setTransportMessage ("The DAW is playing: use its transport");
    });
    bind (pauseBtn, [this] { proc.pause(); });
    bind (stopBtn, [this] { proc.stop(); });
    bind (playSelBtn, [this] { transportPlaySelection(); });
    bind (loopBtn, [this] { proc.setLoop (loopBtn.getToggleState()); });
    bind (linkBtn, [this] { if (linkBtn.getToggleState()) proc.locate (proc.document().getCursor()); });
    bind (syncSelBtn, [] {});
    bind (anchorBtn, [this]
    {
        proc.setAnchorToHostPosition();
        setTransportMessage ("File start anchored at " + nav::formatTime (proc.getAnchorSeconds(), 3) + " on the DAW timeline");
    });
    for (auto* b : { &loopBtn, &linkBtn, &syncSelBtn })
        b->setClickingTogglesState (true);
    linkBtn.setToggleState (true, juce::dontSendNotification);
    syncSelBtn.setToggleState (true, juce::dontSendNotification);
    startBtn.setTooltip ("Back to the start of the clip / file (Return)");
    playBtn.setTooltip ("Play / stop (Space). In ARA it starts the DAW transport");
    pauseBtn.setTooltip ("Pause / resume at the current position (Alt+Space)");
    stopBtn.setTooltip ("Stop and return to where playback started (Space)");
    playSelBtn.setTooltip ("Play the selection (Shift+Space)");
    loopBtn.setTooltip ("Loop the selection, or the whole clip (L). In ARA it sets the DAW cycle");
    linkBtn.setTooltip ("Link the edit cursor and the playhead: moving the cursor moves the DAW playhead");
    syncSelBtn.setTooltip ("Follow the DAW: selecting a clip or a time range in the DAW selects it here (ARA)");
    anchorBtn.setTooltip ("Insert mode: the file starts at the current DAW position (saved with the session)");
    for (auto* l : { &posLabel, &barsLabel, &tempoLabel, &modeLabel })
    {
        l->setColour (juce::Label::textColourId, theme::text());
        addAndMakeVisible (*l);
    }
    posLabel.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 16.0f, juce::Font::bold));
    barsLabel.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 16.0f, juce::Font::bold));
    tempoLabel.setFont (juce::FontOptions (13.0f));
    modeLabel.setFont (juce::FontOptions (12.0f));
    posLabel.setTooltip ("Playhead (or cursor) on the DAW timeline");
    barsLabel.setTooltip ("Bars | beats | ticks (960 per beat), from the DAW tempo map");
    modeLabel.setJustificationType (juce::Justification::centredRight);
    fitBtn.setTooltip ("Whole file (\\, Cmd+0, Alt+A, double-click)");
    fitSelBtn.setTooltip ("Zoom to selection (Z). E / Alt+F toggles back");
    zoomCurBtn.setTooltip ("1 sample per pixel at the cursor. Cmd+Up = sample level");
    zinBtn.setTooltip ("Zoom in horizontally (= T Cmd+] wheel)");
    zoutBtn.setTooltip ("Zoom out horizontally (- R Cmd+[ wheel)");
    vinBtn.setTooltip ("Zoom in amplitude (Up, Alt+=, Alt+wheel)");
    voutBtn.setTooltip ("Zoom out amplitude (Down, Alt+-, Alt+wheel)");
    fitAmpBtn.setTooltip ("Fit amplitude to the visible peaks (V)");
    centerAmpBtn.setTooltip ("Reset amplitude zoom (Shift+V, double-click the amplitude ruler)");
    navBackBtn.setTooltip ("Previous view ([)");
    navFwdBtn.setTooltip ("Next view (])");
    helpBtn.setTooltip ("Navigation and zoom shortcuts");

    bind (selAllBtn, [this] { proc.document().selectAll(); wave.repaint(); });
    bind (selNoneBtn, [this] { proc.document().clearSelection(); wave.repaint(); });
    bind (selInvBtn, [this] { proc.document().invertSelection(); wave.repaint(); });
    bind (selExpBtn, [this] { proc.document().expandSelection (juce::jmax (1, paramRadius.getText().getIntValue())); wave.repaint(); });
    bind (selConBtn, [this] { proc.document().contractSelection (juce::jmax (1, paramRadius.getText().getIntValue())); wave.repaint(); });
    bind (prevSelBtn, [this] { proc.document().selectionPrev(); wave.repaint(); });
    bind (nextSelBtn, [this] { proc.document().selectionNext(); wave.repaint(); });
    bind (navBackBtn, [this] { wave.navBack(); });
    bind (navFwdBtn, [this] { wave.navForward(); });
    bind (copyBtn, [this] { proc.document().copySelection(); });
    bind (pasteBtn, [this]
    {
        const int at = proc.document().hasSelection() ? proc.document().selectionEnd() + 1 : proc.document().getCursor();
        proc.document().pasteAt (at); afterEdit();
    });
    bind (dupBtn, [this] { proc.document().duplicateSelection(); afterEdit(); });
    bind (replBtn, [this] { proc.document().replaceSelectionFromClipboard(); afterEdit(); });
    bind (delBtn, [this]
    {
        juce::String err;
        const auto mode = (DeleteMode) deleteMode.getSelectedItemIndex();
        proc.preview().previewDelete (proc.document(), mode, err);
        wave.repaint();
    });
    bind (goIndexBtn, [this]
    {
        if (wave.goTo (indexBox.getText())) refreshInspector();
        else status.setText ("Go to: unknown position format", juce::dontSendNotification);
    });
    bind (setValBtn, [this]
    {
        const int i = proc.document().getCursor();
        proc.engine().setSample (wave.getActiveChannel(), i, valueBox.getText().getFloatValue());
        afterEdit();
    });
    bind (selTimeBtn, [this]
    {
        auto parts = juce::StringArray::fromTokens (timeBox.getText(), " ,;", "");
        if (parts.size() >= 2) selectByTime (proc.document(), parts[0].getDoubleValue(), parts[1].getDoubleValue(), false);
        wave.repaint();
    });
    bind (selAmpBtn, [this]
    {
        selectByAmplitude (proc.document(), ampMin.getText().getFloatValue(), ampMax.getText().getFloatValue(), false);
        wave.repaint();
    });
    bind (selFormBtn, [this]
    {
        FormulaEnv env;
        env.a = paramA.getText().getDoubleValue();
        env.b = paramB.getText().getDoubleValue();
        env.seed = paramSeed.getText().getIntValue();
        selectByFormula (proc.document(), formula.getText(), (LogicOp) logicMode.getSelectedItemIndex(), env);
        wave.repaint();
    });
    bind (seqAddBtn, [this]
    {
        SeqStep s;
        fillParamsFromUi (s.params);
        s.name = operation.getText();
        proc.sequencer().addStep (s);
        seqList.updateContent();
    });
    bind (seqDelBtn, [this] { proc.sequencer().removeStep (seqList.getSelectedRow()); seqList.updateContent(); });
    bind (seqUpBtn, [this] { const int r = seqList.getSelectedRow(); proc.sequencer().moveStep (r, r - 1); seqList.updateContent(); });
    bind (seqDnBtn, [this] { const int r = seqList.getSelectedRow(); proc.sequencer().moveStep (r, r + 1); seqList.updateContent(); });
    bind (seqPrevBtn, [this]
    {
        juce::String err;
        if (! proc.sequencer().previewTo (proc.document(), proc.preview(), seqList.getSelectedRow(), err))
            status.setText (err, juce::dontSendNotification);
        wave.repaint();
    });
    bind (seqApplyBtn, [this]
    {
        juce::String err;
        proc.preview().cancel (proc.document());
        if (! proc.sequencer().applyAll (proc.document(), err)) status.setText (err, juce::dontSendNotification);
        afterEdit();
    });
    bind (seqSaveBtn, [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Save sequence", juce::File(), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode, [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult() != juce::File()) fc.getResult().replaceWithText (proc.sequencer().saveJson());
        });
    });
    bind (seqLoadBtn, [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load sequence", juce::File(), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult().existsAsFile()) { proc.sequencer().loadJson (fc.getResult().loadFileAsString()); seqList.updateContent(); }
        });
    });
    bind (ruleSaveBtn, [this]
    {
        SelectionRule r;
        r.name = operation.getText();
        r.formula = formula.getText();
        r.threshold = paramA.getText().getFloatValue();
        r.threshold2 = paramB.getText().getFloatValue();
        r.window = paramWin.getText().getIntValue();
        proc.savedRules.push_back (r);
        chooser = std::make_unique<juce::FileChooser> ("Save rules", juce::File(), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode, [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult() != juce::File()) fc.getResult().replaceWithText (serializeRules (proc.savedRules));
        });
    });
    bind (ruleLoadBtn, [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load rules", juce::File(), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult().existsAsFile()) deserializeRules (fc.getResult().loadFileAsString(), proc.savedRules);
        });
    });
    bind (layoutSaveBtn, [this] { saveLayout(); });
    bind (layoutDefBtn, [this] { restoreDefaultLayout(); });

    zoomBox.onReturnKey = [this] { wave.setCustomZoom (zoomBox.getText().getDoubleValue()); };
    ampMin.onReturnKey = [this] { wave.setCustomAmp (ampMin.getText().getDoubleValue(), ampMax.getText().getDoubleValue()); };
    ampMax.onReturnKey = ampMin.onReturnKey;

    bindDocument();
    restoreLayout();
    applyUiColours();
    syncNavControls();
    if (auto* view = getARAEditorView())
    {
        view->addListener (this);
        onNewSelection (view->getViewSelection());
    }
    proc.updateSync();
    refreshTransport();
    startTimerHz (30);
    refreshHistory();
    refreshInspector();
}

void ChouchouCouperEditor::rebuildOpList()
{
    operation.clear (juce::dontSendNotification);
    int id = 1;
    for (const auto& op : opCatalog())
        if (category.getText() == op.category)
            operation.addItem (op.name, id++);
    operation.setSelectedItemIndex (0, juce::sendNotification);
}

void ChouchouCouperEditor::fillParamsFromUi (OpParams& p)
{
    p.a = paramA.getText().getDoubleValue();
    p.b = paramB.getText().getDoubleValue();
    p.window = juce::jmax (1, paramWin.getText().getIntValue());
    p.seed = paramSeed.getText().getIntValue();
    p.radius = juce::jmax (1, paramRadius.getText().getIntValue());
    p.formula = formula.getText();
    p.script = script.getText();
    p.stereoLink = stereoLink.getToggleState();
    p.crossfade = crossfade.getToggleState();
    p.zeroCross = zeroCross.getToggleState();
    p.boundary = (BoundaryMode) boundary.getSelectedItemIndex();
    p.rep = (NumericRep) numericRep.getSelectedItemIndex();
    p.deleteMode = (DeleteMode) deleteMode.getSelectedItemIndex();
    p.channel = proc.stereoLinked() ? -1 : wave.getActiveChannel();
    const int id = operation.getSelectedId();
    int k = 0;
    for (const auto& op : opCatalog())
        if (category.getText() == op.category)
            if (++k == id) { p.op = op.id; break; }
}

void ChouchouCouperEditor::runPreview()
{
    OpParams p; fillParamsFromUi (p);
    juce::String err;
    if (p.op.startsWith ("sel_"))
    {
        if (! applyNamedOp (proc.document(), p, err)) status.setText (err, juce::dontSendNotification);
    }
    else if (! proc.preview().previewOp (proc.document(), p, err))
        status.setText ("Preview: " + err, juce::dontSendNotification);
    else
        status.setText ("Preview ready - Apply or Cancel", juce::dontSendNotification);
    wave.repaint();
    refreshInspector();
}

void ChouchouCouperEditor::runApply()
{
    if (proc.preview().isActive()) proc.preview().apply (proc.document());
    else
    {
        OpParams p; fillParamsFromUi (p);
        juce::String err;
        if (! applyNamedOp (proc.document(), p, err)) status.setText (err, juce::dontSendNotification);
    }
    afterEdit();
}

void ChouchouCouperEditor::runCancel()
{
    proc.preview().cancel (proc.document());
    wave.repaint();
}

void ChouchouCouperEditor::afterEdit()
{
    proc.notifyEdited();
    refreshHistory();
    refreshInspector();
    wave.repaint();
}

void ChouchouCouperEditor::bindDocument()
{
    auto* doc = &proc.document();
    if (boundDoc == doc) return;
    const bool switching = boundDoc != nullptr;
    if (boundDoc != nullptr) boundDoc->onChanged = {};
    boundDoc = doc;
    boundDoc->onChanged = [this] { juce::MessageManager::callAsync ([this] { refreshHistory(); refreshInspector(); wave.repaint(); }); };
    lastCursor = doc->getCursor();
    fittedOnce = false;
    if (switching && doc->isLoaded() && wave.getWidth() > 0)
    {
        wave.zoomToFit();
        fittedOnce = true;
        refreshHistory();
    }
}

ChouchouCouperEditor::~ChouchouCouperEditor()
{
    saveLayout();
    if (auto* view = getARAEditorView()) view->removeListener (this);
    if (boundDoc != nullptr) boundDoc->onChanged = {};
    stopTimer();
}

void ChouchouCouperEditor::applyUiColours()
{
    title.setColour (juce::Label::textColourId, theme::text());
    status.setColour (juce::Label::textColourId, theme::dim());
    for (auto* l : { &posLabel, &barsLabel, &tempoLabel })
        l->setColour (juce::Label::textColourId, theme::text());
    modeLabel.setColour (juce::Label::textColourId, theme::dim());
    for (auto* c : getChildren())
        if (auto* b = dynamic_cast<juce::TextButton*> (c))
        {
            b->setColour (juce::TextButton::buttonColourId, theme::panel2());
            b->setColour (juce::TextButton::buttonOnColourId, theme::accent().withAlpha (0.55f));
            b->setColour (juce::TextButton::textColourOffId, theme::text());
            b->setColour (juce::TextButton::textColourOnId, theme::text());
        }
}

void ChouchouCouperEditor::syncToolButtons()
{
    for (int i = 0; i < toolBtns.size() && i < (int) toolIds.size(); ++i)
        toolBtns[i]->setToggleState (toolIds[(size_t) i] == wave.getTool(), juce::dontSendNotification);
}

void ChouchouCouperEditor::syncNavControls()
{
    followMode.setSelectedItemIndex ((int) wave.getFollowMode(), juce::dontSendNotification);
    if (! zoomBox.hasKeyboardFocus (false))
        zoomBox.setText (juce::String (wave.getSamplesPerPixel(), wave.getSamplesPerPixel() < 10.0 ? 4 : 1), juce::dontSendNotification);
}

void ChouchouCouperEditor::showShortcutHelp()
{
    auto text = std::make_unique<juce::TextEditor>();
    text->setMultiLine (true);
    text->setReadOnly (true);
    text->setCaretVisible (false);
    text->setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
    text->setColour (juce::TextEditor::backgroundColourId, theme::panel());
    text->setColour (juce::TextEditor::textColourId, theme::text());
    text->setText (WaveView::shortcutHelp(), false);
    text->setSize (560, 600);
    juce::CallOutBox::launchAsynchronously (std::move (text), helpBtn.getScreenBounds(), nullptr);
}

void ChouchouCouperEditor::timerCallback()
{
    bindDocument();
    auto& doc = proc.document();
    if (doc.isLoaded())
    {
        if (doc.hasSelection()) proc.setLoopRange (doc.selectionStart(), doc.selectionEnd() + 1);
        else proc.setLoopRange (0, doc.getNumSamples());
    }
    proc.updateSync();
    const int cur = doc.getCursor();
    if (cur != lastCursor)
    {
        lastCursor = cur;
        if (linkBtn.getToggleState() && doc.isLoaded()) proc.locate (cur);
    }
    wave.followPlayback();
    refreshTransport();
    if (juce::Component::getCurrentlyFocusedComponent() == nullptr && wave.isShowing())
        wave.grabKeyboardFocus();
    wave.repaint();
}

void ChouchouCouperEditor::changeListenerCallback (juce::ChangeBroadcaster*) {}

void ChouchouCouperEditor::onNewSelection (const juce::ARAViewSelection& selection)
{
    if (! syncSelBtn.getToggleState()) return;
    proc.selectFromHost (selection);
    bindDocument();
    lastCursor = proc.document().getCursor();
    refreshInspector();
    wave.repaint();
}

void ChouchouCouperEditor::transportPlaySelection()
{
    auto& doc = proc.document();
    const bool ok = doc.hasSelection() ? proc.playRange (doc.selectionStart(), doc.selectionEnd() + 1) : proc.play();
    if (! ok) setTransportMessage ("The DAW is playing: use its transport");
}

void ChouchouCouperEditor::setTransportMessage (const juce::String& text)
{
    transportMessage = text;
    transportMessageTicks = 90;
    refreshTransport();
}

void ChouchouCouperEditor::refreshTransport()
{
    using Mode = ChouchouCouperAudioProcessor::SyncMode;
    const auto mode = proc.syncMode();
    const auto ph = proc.playheadView();
    const auto& tl = proc.timelineMap();
    const auto& tm = proc.tempoMap();
    const auto h = proc.hostInfo();
    auto& doc = proc.document();

    const double index = ph.index >= 0.0 ? ph.index : (double) doc.getCursor();
    const double sec = tl.secondsAt (index);
    posLabel.setText (nav::formatTime (sec, 3), juce::dontSendNotification);
    barsLabel.setText (tm.formatBarBeat (sec), juce::dontSendNotification);
    juce::String tempoText = juce::String (tm.bpmAt (sec), 2) + " bpm  " + tm.signatureText (sec);
    if (mode == Mode::Standalone) tempoText << "  (no DAW)";
    if (h.recording) tempoText << "  REC";
    tempoLabel.setText (tempoText, juce::dontSendNotification);

    juce::String modeText;
    if (transportMessageTicks > 0)
    {
        --transportMessageTicks;
        modeText = transportMessage;
    }
    else
    {
        modeText = proc.syncModeText() + "  -  ";
        modeText << (proc.isRunning() ? (ph.fromHost ? "DAW playing" : "Playing") : proc.isPaused() ? "Paused" : "Stopped");
        if (h.looping) modeText << "  (DAW loop)";
    }
    modeLabel.setText (modeText, juce::dontSendNotification);

    const bool control = proc.canControlTransport() && doc.isLoaded();
    for (auto* b : { &startBtn, &playBtn, &pauseBtn, &stopBtn, &playSelBtn })
        b->setEnabled (control);
    playBtn.setToggleState (proc.isRunning(), juce::dontSendNotification);
    pauseBtn.setToggleState (proc.isPaused(), juce::dontSendNotification);
    loopBtn.setToggleState (proc.isLoopOn(), juce::dontSendNotification);
    anchorBtn.setEnabled (mode == Mode::HostInsert);
    syncSelBtn.setEnabled (mode == Mode::AraHost || mode == Mode::AraLocal);
}

void ChouchouCouperEditor::refreshHistory()
{
    history.updateContent();
    history.repaint();
    seqList.updateContent();
}

void ChouchouCouperEditor::refreshInspector()
{
    inspector.refresh();
}

juce::File ChouchouCouperEditor::layoutFile() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("chouchoucouper-layout.json");
}

void ChouchouCouperEditor::saveLayout()
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("inspectorW", inspectorW);
    o->setProperty ("opsW", opsW);
    o->setProperty ("inspectorVisible", inspectorVisible);
    o->setProperty ("opsVisible", opsVisible);
    o->setProperty ("light", theme::light);
    o->setProperty ("w", getWidth());
    o->setProperty ("h", getHeight());
    layoutFile().replaceWithText (juce::JSON::toString (juce::var (o), true));
}

void ChouchouCouperEditor::restoreLayout()
{
    if (! layoutFile().existsAsFile()) return;
    auto v = juce::JSON::parse (layoutFile().loadFileAsString());
    inspectorW = (int) v.getProperty ("inspectorW", 240);
    opsW = (int) v.getProperty ("opsW", 280);
    inspectorVisible = (bool) v.getProperty ("inspectorVisible", true);
    opsVisible = (bool) v.getProperty ("opsVisible", true);
    theme::light = (bool) v.getProperty ("light", false);
    showInspector.setToggleState (inspectorVisible, juce::dontSendNotification);
    showOps.setToggleState (opsVisible, juce::dontSendNotification);
    lightTheme.setToggleState (theme::light, juce::dontSendNotification);
    setSize ((int) v.getProperty ("w", 1400), (int) v.getProperty ("h", 820));
}

void ChouchouCouperEditor::restoreDefaultLayout()
{
    inspectorW = 240; opsW = 280; inspectorVisible = true; opsVisible = true; theme::light = false;
    showInspector.setToggleState (true, juce::dontSendNotification);
    showOps.setToggleState (true, juce::dontSendNotification);
    lightTheme.setToggleState (false, juce::dontSendNotification);
    setSize (1400, 820);
    resized();
}

void ChouchouCouperEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg());
    g.setColour (theme::panel());
    if (opsVisible) g.fillRect (getLocalBounds().removeFromRight (opsW));
    if (inspectorVisible) g.fillRect (juce::Rectangle<int> (getWidth() - (opsVisible ? opsW : 0) - inspectorW, 0, inspectorW, getHeight()));
}

void ChouchouCouperEditor::resized()
{
    auto r = getLocalBounds();
    auto ops = opsVisible ? r.removeFromRight (opsW).reduced (6) : juce::Rectangle<int>();
    auto insp = inspectorVisible ? r.removeFromRight (inspectorW).reduced (4) : juce::Rectangle<int>();
    title.setBounds (r.removeFromTop (24).reduced (8, 2));
    auto bar = r.removeFromTop (26).reduced (6, 1);
    auto place = [&] (juce::Component& b, int w) { b.setBounds (bar.removeFromLeft (w).reduced (1, 0)); };
    place (loadBtn, 50); place (loadZBtn, 58); place (exportBtn, 58);
    place (undoBtn, 48); place (redoBtn, 48); place (commitBtn, 62); place (revertBtn, 58);
    place (previewBtn, 64); place (applyBtn, 54); place (cancelBtn, 58);

    auto bar2 = r.removeFromTop (26).reduced (6, 1);
    const int toolW = juce::jlimit (40, 58, bar2.getWidth() / juce::jmax (1, toolBtns.size()));
    for (auto* b : toolBtns) b->setBounds (bar2.removeFromLeft (toolW).reduced (1, 0));

    auto bar3 = r.removeFromTop (26).reduced (6, 1);
    auto place3 = [&] (juce::Component& b, int w) { b.setBounds (bar3.removeFromLeft (w).reduced (1, 0)); };
    place3 (selAllBtn, 40); place3 (selNoneBtn, 48); place3 (selInvBtn, 40); place3 (selExpBtn, 62); place3 (selConBtn, 70);
    place3 (prevSelBtn, 64); place3 (nextSelBtn, 64);
    place3 (copyBtn, 48); place3 (pasteBtn, 50); place3 (dupBtn, 42); place3 (replBtn, 62); place3 (delBtn, 58);
    place3 (deleteMode, 120);

    auto bar4 = r.removeFromTop (26).reduced (6, 1);
    auto place4 = [&] (juce::Component& b, int w) { b.setBounds (bar4.removeFromLeft (w).reduced (1, 0)); };
    place4 (fitBtn, 34); place4 (fitSelBtn, 34); place4 (zoomCurBtn, 34);
    place4 (zinBtn, 36); place4 (zoutBtn, 36); place4 (vinBtn, 36); place4 (voutBtn, 36);
    place4 (fitAmpBtn, 58); place4 (centerAmpBtn, 50); place4 (navBackBtn, 26); place4 (navFwdBtn, 26);
    helpBtn.setBounds (bar4.removeFromRight (28).reduced (1, 0));
    place4 (zoomPreset, 76); place4 (followMode, 108); place4 (ampScale, 70);
    gotoBox.setBounds (bar4.reduced (1, 0));

    auto bar5 = r.removeFromTop (28).reduced (6, 1);
    auto place5 = [&] (juce::Component& c, int w) { c.setBounds (bar5.removeFromLeft (w).reduced (1, 0)); };
    place5 (startBtn, 30); place5 (playBtn, 46); place5 (pauseBtn, 50); place5 (stopBtn, 44); place5 (playSelBtn, 62);
    place5 (loopBtn, 46); place5 (linkBtn, 42); place5 (syncSelBtn, 62); place5 (anchorBtn, 56);
    bar5.removeFromLeft (8);
    place5 (posLabel, 112); place5 (barsLabel, 112);
    place5 (tempoLabel, 170);
    modeLabel.setBounds (bar5.reduced (1, 0));

    status.setBounds (r.removeFromBottom (20).reduced (8, 0));
    wave.setBounds (r.reduced (6, 3));
    if (! fittedOnce && proc.document().isLoaded() && wave.getWidth() > 0)
    {
        wave.zoomToFit();
        fittedOnce = true;
    }

    if (inspectorVisible)
    {
        inspector.setBounds (insp.removeFromTop (insp.getHeight() - 90));
        numericRep.setBounds (insp.removeFromTop (22));
        history.setBounds (insp);
    }
    else inspector.setBounds ({});

    if (! opsVisible) return;
    auto row = [&] (std::initializer_list<juce::Component*> cs, int h = 24)
    {
        auto line = ops.removeFromTop (h);
        const int w = juce::jmax (20, line.getWidth() / (int) cs.size());
        for (auto* c : cs) c->setBounds (line.removeFromLeft (w).reduced (1));
        ops.removeFromTop (3);
    };
    row ({ &category, &operation });
    row ({ &featurePreset, &logicMode });
    formulaLabel.setBounds (ops.removeFromTop (16));
    formula.setBounds (ops.removeFromTop (22)); ops.removeFromTop (3);
    row ({ &paramA, &paramB, &paramWin, &paramSeed, &paramRadius });
    script.setBounds (ops.removeFromTop (64)); ops.removeFromTop (3);
    row ({ &boundary, &channelView });
    row ({ &snapMode, &rulerMode });
    row ({ &stereoLink, &crossfade, &zeroCross });
    row ({ &showInspector, &showOps, &lightTheme });
    row ({ &indexBox, &goIndexBtn, &valueBox, &setValBtn });
    row ({ &timeBox, &selTimeBtn, &ampMin, &ampMax, &selAmpBtn });
    row ({ &selFormBtn, &zoomBox });
    row ({ &seqAddBtn, &seqDelBtn, &seqUpBtn, &seqDnBtn });
    row ({ &seqPrevBtn, &seqApplyBtn, &seqSaveBtn, &seqLoadBtn });
    row ({ &ruleSaveBtn, &ruleLoadBtn, &layoutSaveBtn, &layoutDefBtn });
    seqList.setBounds (ops);
}

bool ChouchouCouperEditor::keyPressed (const juce::KeyPress& k)
{
    if (wave.keyPressed (k)) return true;
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))
    { undoBtn.triggerClick(); return true; }
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)
        || k == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0))
    { redoBtn.triggerClick(); return true; }
    if (k == juce::KeyPress ('c', juce::ModifierKeys::commandModifier, 0))
    { proc.document().copySelection(); return true; }
    if (k == juce::KeyPress ('v', juce::ModifierKeys::commandModifier, 0))
    { pasteBtn.triggerClick(); return true; }
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey)
    { delBtn.triggerClick(); return true; }
    if (k == juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0) && proc.document().isLoaded())
    { proc.document().selectAll(); wave.repaint(); return true; }
    if (k == juce::KeyPress ('p', juce::ModifierKeys::commandModifier, 0))
    { previewBtn.triggerClick(); return true; }
    if (k == juce::KeyPress::returnKey && k.getModifiers().isCommandDown())
    { applyBtn.triggerClick(); return true; }
    if (k == juce::KeyPress::escapeKey)
    { cancelBtn.triggerClick(); return true; }

    const auto mods = k.getModifiers();
    // As a plain insert the DAW keeps its own Space / Return shortcuts.
    const bool ownsKeys = proc.syncMode() != ChouchouCouperAudioProcessor::SyncMode::HostInsert;
    if (k.getKeyCode() == juce::KeyPress::spaceKey && ! mods.isCommandDown() && ! mods.isCtrlDown() && ownsKeys)
    {
        if (mods.isShiftDown()) transportPlaySelection();
        else if (mods.isAltDown()) proc.pause();
        else proc.togglePlayStop();
        refreshTransport();
        return true;
    }
    if (k.getKeyCode() == juce::KeyPress::returnKey && ! mods.isAnyModifierKeyDown() && ownsKeys)
    { proc.returnToStart(); return true; }
    const int kc = k.getKeyCode();
    if (kc > 0 && kc < 256 && juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) kc) == 'l'
        && ! mods.isCommandDown() && ! mods.isAltDown() && ! mods.isCtrlDown())
    {
        proc.setLoop (! proc.isLoopOn());
        refreshTransport();
        return true;
    }
    return false;
}
