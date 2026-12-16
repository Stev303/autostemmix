#include "PluginEditor.h"
#include <thread>

AutoStemFixProcessorEditor::AutoStemFixProcessorEditor (AutoStemFixProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (760, 482);

    for (size_t i = 0; i < modeButtons.size(); ++i)
    {
        modeButtons[i].setButtonText (modeNames[i]);
        modeButtons[i].setClickingTogglesState (false);
        modeButtons[i].onClick = [this, i] { selectStemMode (static_cast<int> (i)); };
        addAndMakeVisible (modeButtons[i]);
    }

    lockStemButton.setColour (juce::ToggleButton::textColourId, juce::Colour (0xFF38BDF8));
    lockStemButton.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xFF38BDF8));
    addAndMakeVisible (lockStemButton);

    limiterButton.setColour (juce::ToggleButton::textColourId, juce::Colour (0xFFA3E635));
    limiterButton.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xFFA3E635));
    addAndMakeVisible (limiterButton);

    bypassButton.setColour (juce::ToggleButton::textColourId, juce::Colour (0xFFF87171));
    bypassButton.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xFFF87171));
    addAndMakeVisible (bypassButton);

    lockStemAttachment = std::make_unique<ButtonAttachment> (audioProcessor.apvts, "lockStem", lockStemButton);
    limiterAttachment  = std::make_unique<ButtonAttachment> (audioProcessor.apvts, "limiter",  limiterButton);
    bypassAttachment   = std::make_unique<ButtonAttachment> (audioProcessor.apvts, "bypass",   bypassButton);

    aiListenButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xFF0EA5E9));
    aiListenButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    aiListenButton.onClick = [this] { onAIAutoListenClicked(); };
    addAndMakeVisible (aiListenButton);

    aiPromptBox.setTextToShowWhenEmpty ("Ketik perintah AI (cth: vokal tebal anti desis / piano lebar jernih)...", juce::Colour (0xFF64748B));
    aiPromptBox.setText (audioProcessor.savedPromptText, juce::dontSendNotification);
    aiPromptBox.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xFF0F131A));
    aiPromptBox.setColour (juce::TextEditor::textColourId, juce::Colours::white);
    aiPromptBox.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xFF2B3544));
    aiPromptBox.onTextChange = [this] { audioProcessor.savedPromptText = aiPromptBox.getText(); };
    aiPromptBox.onReturnKey  = [this] { onApplyAIPromptClicked(); };
    addAndMakeVisible (aiPromptBox);

    geminiKeyBox.setTextToShowWhenEmpty ("Opsional: Gemini API Key", juce::Colour (0xFF64748B));
    geminiKeyBox.setPasswordCharacter (0x2022);
    geminiKeyBox.setText (audioProcessor.savedGeminiApiKey, juce::dontSendNotification);
    geminiKeyBox.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xFF0F131A));
    geminiKeyBox.setColour (juce::TextEditor::textColourId, juce::Colour (0xFFCBD5E1));
    geminiKeyBox.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xFF2B3544));
    geminiKeyBox.onTextChange = [this] { audioProcessor.savedGeminiApiKey = geminiKeyBox.getText().trim(); };
    addAndMakeVisible (geminiKeyBox);

    aiPromptApplyButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xFF7C3AED));
    aiPromptApplyButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    aiPromptApplyButton.onClick = [this] { onApplyAIPromptClicked(); };
    addAndMakeVisible (aiPromptApplyButton);

    statusLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setFont (juce::FontOptions (12.0f, juce::Font::plain));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xFF94A3B8));
    addAndMakeVisible (statusLabel);

    struct KnobMeta
    {
        const char* paramId;
        const char* title;
        const char* suffix;
        juce::uint32 colourHex;
    };

    const std::array<KnobMeta, kNumKnobs> metas {{
        { "bleedCut",  "BLEED CUT",  " %",  0xFF38BDF8 },
        { "deMud",     "DE-MUD",     " %",  0xFF818CF8 },
        { "deSwish",   "DE-SWISH",   " %",  0xFF22D3EE },
        { "bleedGate", "BLEED GATE", " %",  0xFF34D399 },
        { "scDuck",    "SC DUCK",    " %",  0xFFC084FC },
        { "punch",     "PUNCH",      " %",  0xFFF59E0B },
        { "warmth",    "WARMTH",     " %",  0xFFFB7185 },
        { "air",       "AIR",        " %",  0xFF60A5FA },
        { "width",     "WIDTH",      " %",  0xFF2DD4BF },
        { "outTrim",   "OUT TRIM",   " dB", 0xFFA3E635 }
    }};

    for (size_t i = 0; i < kNumKnobs; ++i)
    {
        auto& slider = sliders[i];
        auto& label  = labels[i];

        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
        slider.setTextValueSuffix (metas[i].suffix);
        slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (metas[i].colourHex));
        slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xFF28303D));
        slider.setColour (juce::Slider::thumbColourId, juce::Colours::white);
        slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xFFE2E8F0));
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (slider);

        label.setText (metas[i].title, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        label.setColour (juce::Label::textColourId, juce::Colour (0xFF94A3B8));
        addAndMakeVisible (label);

        sliderAttachments[i] = std::make_unique<SliderAttachment> (audioProcessor.apvts, metas[i].paramId, slider);
    }

    audioProcessor.apvts.addParameterListener ("stemMode", this);
    refreshModeHighlight();
}

AutoStemFixProcessorEditor::~AutoStemFixProcessorEditor()
{
    stopTimer();
    audioProcessor.cancelAIListening();
    audioProcessor.apvts.removeParameterListener ("stemMode", this);
}

void AutoStemFixProcessorEditor::setParameterFloat (const juce::String& paramId, float plainValue)
{
    if (auto* param = audioProcessor.apvts.getParameter (paramId))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
        param->endChangeGesture();
    }
}

void AutoStemFixProcessorEditor::selectStemMode (int index)
{
    setParameterFloat ("stemMode", static_cast<float> (index));
    refreshModeHighlight();
}

void AutoStemFixProcessorEditor::parameterChanged (const juce::String&, float)
{
    juce::Component::SafePointer<AutoStemFixProcessorEditor> safeThis (this);
    juce::MessageManager::callAsync ([safeThis]
    {
        if (safeThis != nullptr)
            safeThis->refreshModeHighlight();
    });
}

void AutoStemFixProcessorEditor::refreshModeHighlight()
{
    const int activeMode = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("stemMode")->load());

    for (size_t i = 0; i < modeButtons.size(); ++i)
    {
        const bool isActive = (static_cast<int> (i) == activeMode);
        modeButtons[i].setColour (juce::TextButton::buttonColourId,
                                  isActive ? juce::Colour (0xFF0284C7) : juce::Colour (0xFF1E2530));
        modeButtons[i].setColour (juce::TextButton::textColourOffId,
                                  isActive ? juce::Colours::white : juce::Colour (0xFF94A3B8));
        modeButtons[i].repaint();
    }

    static const char* descriptions[6] = {
        "VOCAL: HPF 45-120 Hz | De-Mud 210 Hz | De-Swish 6.5 kHz | Sibilance & Bleed Control",
        "DRUMS: Sub-Tight 22-42 Hz | De-Mud 320 Hz | De-Swish 7.8 kHz | Max Kick/Snare Punch",
        "BASS: Sub-Focus 25-42 Hz | LPF Bleed Cut | De-Mud 260 Hz | Mono-Safe Low End",
        "GUITAR: HPF 65-140 Hz | De-Mud 240 Hz | De-Swish 5.8 kHz | Pick Attack & Stereo",
        "PIANO: Warm HPF 35-95 Hz | De-Mud 235 Hz | De-Swish 5.2 kHz | Hammer Punch & Wide Air",
        "OTHER: HPF 50-130 Hz | De-Mud 270 Hz | De-Swish 6.0 kHz | Wide Synth/String Space"
    };

    const int safeIdx = juce::jlimit (0, 5, activeMode);
    statusLabel.setText (descriptions[safeIdx], juce::dontSendNotification);
}

void AutoStemFixProcessorEditor::applyAISettings (const AIRecommendedSettings& s)
{
    selectStemMode (s.detectedStemMode);
    setParameterFloat ("bleedCut",  s.bleedCut);
    setParameterFloat ("deMud",     s.deMud);
    setParameterFloat ("deSwish",   s.deSwish);
    setParameterFloat ("bleedGate", s.bleedGate);
    setParameterFloat ("scDuck",    s.scDuck);
    setParameterFloat ("punch",     s.punch);
    setParameterFloat ("warmth",    s.warmth);
    setParameterFloat ("air",       s.air);
    setParameterFloat ("width",     s.width);
    setParameterFloat ("outTrim",   s.outTrim);

    if (s.summary.isNotEmpty())
        statusLabel.setText (s.summary, juce::dontSendNotification);
}

void AutoStemFixProcessorEditor::onAIAutoListenClicked()
{
    if (audioProcessor.getAIListenState() == 1)
    {
        stopTimer();
        aiListenButton.setButtonText ("AI AUTO-SET (10s)");
        aiListenButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xFF0EA5E9));

        if (audioProcessor.hasEnoughSamplesForEarlyApply())
        {
            const bool lockStem = audioProcessor.apvts.getRawParameterValue ("lockStem")->load() > 0.5f;
            const auto settings = audioProcessor.computeAISettingsFromListen (lockStem);
            if (settings.validSignal)
            {
                applyAISettings (settings);
                return;
            }
        }

        audioProcessor.cancelAIListening();
        statusLabel.setText ("AI Listen dibatalkan.", juce::dontSendNotification);
        return;
    }

    lastObservedSamples = -1;
    stalledTicks = 0;
    audioProcessor.startAIListening();
    aiListenButton.setButtonText ("LISTEN 10.0s (APPLY)");
    aiListenButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xFFF59E0B));
    statusLabel.setText ("AI mendengarkan 10 detik (atau klik tombol lagi kapan saja untuk langsung apply)...", juce::dontSendNotification);

    // Lightweight 10 Hz poll ONLY while listening (auto-stops immediately when done)
    startTimerHz (10);
}

void AutoStemFixProcessorEditor::timerCallback()
{
    const int state = audioProcessor.getAIListenState();

    if (state == 2)
    {
        stopTimer();
        aiListenButton.setButtonText ("AI AUTO-SET (10s)");
        aiListenButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xFF0EA5E9));

        const bool lockStem = audioProcessor.apvts.getRawParameterValue ("lockStem")->load() > 0.5f;
        const auto settings = audioProcessor.computeAISettingsFromListen (lockStem);
        if (settings.validSignal)
            applyAISettings (settings);
        else
            statusLabel.setText (settings.summary, juce::dontSendNotification);
        return;
    }

    const int currentSamples = audioProcessor.getAICollectedSamples();
    if (currentSamples == lastObservedSamples)
    {
        stalledTicks++;
        if (stalledTicks >= 30) // 3.0s with DAW paused / no audio blocks arriving
        {
            stopTimer();
            audioProcessor.cancelAIListening();
            aiListenButton.setButtonText ("AI AUTO-SET (10s)");
            aiListenButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xFF0EA5E9));
            statusLabel.setText ("AI Timeout: Putar lagu di DAW terlebih dahulu lalu klik AI AUTO-SET (10s).", juce::dontSendNotification);
            return;
        }
    }
    else
    {
        lastObservedSamples = currentSamples;
        stalledTicks = 0;
        const float remSec = audioProcessor.getAIListenRemainingSeconds();
        aiListenButton.setButtonText ("LISTEN " + juce::String (remSec, 1) + "s (APPLY)");
    }
}

void AutoStemFixProcessorEditor::onApplyAIPromptClicked()
{
    const auto prompt = aiPromptBox.getText().trim();
    if (prompt.isEmpty())
    {
        onAIAutoListenClicked();
        return;
    }

    applyLocalBilingualPrompt (prompt);

    const auto apiKey = geminiKeyBox.getText().trim();
    if (apiKey.isNotEmpty() && ! geminiRequestInFlight.load())
    {
        launchAsyncGeminiRequest (prompt, apiKey);
    }
}

void AutoStemFixProcessorEditor::applyLocalBilingualPrompt (const juce::String& rawPrompt)
{
    const auto p = rawPrompt.toLowerCase();
    AIRecommendedSettings s;
    s.validSignal = true;

    int stem = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("stemMode")->load());
    const bool lockStem = audioProcessor.apvts.getRawParameterValue ("lockStem")->load() > 0.5f;

    if (! lockStem)
    {
        if (p.contains ("vocal") || p.contains ("vokal") || p.contains ("suara")) stem = 0;
        else if (p.contains ("drum") || p.contains ("kick") || p.contains ("snare")) stem = 1;
        else if (p.contains ("bass") || p.contains ("bas")) stem = 2;
        else if (p.contains ("guitar") || p.contains ("gitar")) stem = 3;
        else if (p.contains ("piano") || p.contains ("keys") || p.contains ("kibor")) stem = 4;
        else if (p.contains ("other") || p.contains ("synth") || p.contains ("string")) stem = 5;
    }
    s.detectedStemMode = stem;

    s.bleedCut  = (stem == 1) ? 35.0f : (stem == 4) ? 45.0f : 55.0f;
    s.deMud     = 35.0f;
    s.deSwish   = 60.0f;
    s.bleedGate = (stem == 0 || stem == 1) ? 25.0f : 10.0f;
    s.scDuck    = (stem >= 3) ? 30.0f : 0.0f;
    s.punch     = (stem == 1) ? 55.0f : 35.0f;
    s.warmth    = 30.0f;
    s.air       = (stem == 2) ? 0.0f : 25.0f;
    s.width     = (stem == 2) ? 0.0f : (stem == 0) ? 15.0f : 40.0f;
    s.outTrim   = -3.0f;

    if (p.contains ("tebal") || p.contains ("warm") || p.contains ("hangat") || p.contains ("padat") || p.contains ("body"))
    {
        s.warmth = 58.0f;
        s.deMud  = 22.0f;
    }
    if (p.contains ("desis") || p.contains ("swish") || p.contains ("berair") || p.contains ("watery") || p.contains ("halus") || p.contains ("smooth"))
    {
        s.deSwish = 85.0f;
        s.air     = std::min (s.air, 15.0f);
    }
    if (p.contains ("bleed") || p.contains ("bocor") || p.contains ("bersih") || p.contains ("clean") || p.contains ("ketat"))
    {
        s.bleedCut  = 78.0f;
        s.bleedGate = 48.0f;
    }
    if (p.contains ("mendem") || p.contains ("mud") || p.contains ("kotak") || p.contains ("boxy"))
    {
        s.deMud = 68.0f;
    }
    if (p.contains ("nendang") || p.contains ("punch") || p.contains ("tajam") || p.contains ("attack") || p.contains ("hentak"))
    {
        s.punch = 68.0f;
    }
    if (p.contains ("jernih") || p.contains ("bright") || p.contains ("air") || p.contains ("kilau") || p.contains ("crisp"))
    {
        if (stem != 2) s.air = 52.0f;
    }
    if (p.contains ("lebar") || p.contains ("wide") || p.contains ("luas") || p.contains ("stereo"))
    {
        if (stem != 2) s.width = 72.0f;
    }
    if (p.contains ("ruang vokal") || p.contains ("sidechain") || p.contains ("duck") || p.contains ("cover") || p.contains ("karaoke"))
    {
        s.scDuck = 55.0f;
    }

    s.summary = "AI Prompt Applied: \"" + rawPrompt.substring (0, 48) + "\"";
    applyAISettings (s);
}

void AutoStemFixProcessorEditor::launchAsyncGeminiRequest (const juce::String& prompt, const juce::String& apiKey)
{
    geminiRequestInFlight.store (true);
    aiPromptApplyButton.setButtonText ("AI...");
    juce::Component::SafePointer<AutoStemFixProcessorEditor> safeThis (this);

    std::thread ([safeThis, prompt, apiKey]()
    {
        const juce::String endpoint =
            "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash:generateContent?key="
            + juce::URL::addEscapeChars (apiKey, true);

        const juce::String systemInstruction =
            "You are an audio mastering DSP assistant. Return ONLY valid JSON with keys: "
            "stemMode (0=Vocal,1=Drums,2=Bass,3=Guitar,4=Piano,5=Other), "
            "bleedCut (0-100), deMud (0-100), deSwish (0-100), bleedGate (0-100), "
            "scDuck (0-100), punch (0-100), warmth (0-100), air (0-100), width (0-100), outTrim (-12 to 6). "
            "User request: " + prompt;

        juce::DynamicObject::Ptr textObj = new juce::DynamicObject();
        textObj->setProperty ("text", systemInstruction);

        juce::Array<juce::var> partsArr;
        partsArr.add (juce::var (textObj.get()));

        juce::DynamicObject::Ptr contentObj = new juce::DynamicObject();
        contentObj->setProperty ("parts", partsArr);

        juce::Array<juce::var> contentsArr;
        contentsArr.add (juce::var (contentObj.get()));

        juce::DynamicObject::Ptr rootObj = new juce::DynamicObject();
        rootObj->setProperty ("contents", contentsArr);

        const juce::String jsonBody = juce::JSON::toString (juce::var (rootObj.get()), true);

        juce::URL url (endpoint);
        url = url.withPOSTData (jsonBody);

        int statusCode = 0;
        const juce::String headers = "Content-Type: application/json\r\n";
        auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                           .withExtraHeaders (headers)
                           .withConnectionTimeoutMs (5000)
                           .withStatusCode (&statusCode);
        auto stream = url.createInputStream (options);

        juce::String responseText;
        if (stream != nullptr && statusCode == 200)
            responseText = stream->readEntireStreamAsString();

        juce::MessageManager::callAsync ([safeThis, responseText, statusCode]()
        {
            if (safeThis == nullptr)
                return;

            safeThis->geminiRequestInFlight.store (false);
            safeThis->aiPromptApplyButton.setButtonText ("APPLY AI");

            if (statusCode != 200 || responseText.isEmpty())
                return;

            auto parsed = juce::JSON::parse (responseText);
            auto rawText = parsed["candidates"][0]["content"]["parts"][0]["text"].toString();
            const int startBrace = rawText.indexOfChar ('{');
            const int endBrace   = rawText.lastIndexOfChar ('}');
            if (startBrace >= 0 && endBrace > startBrace)
            {
                auto jsonSpec = juce::JSON::parse (rawText.substring (startBrace, endBrace + 1));
                if (jsonSpec.isObject())
                {
                    AIRecommendedSettings gs;
                    gs.validSignal = true;
                    gs.detectedStemMode = juce::jlimit (0, 5, static_cast<int> (jsonSpec.getProperty ("stemMode", 0)));
                    gs.bleedCut  = juce::jlimit (0.0f, 100.0f, static_cast<float> (jsonSpec.getProperty ("bleedCut",  50.0f)));
                    gs.deMud     = juce::jlimit (0.0f, 100.0f, static_cast<float> (jsonSpec.getProperty ("deMud",     35.0f)));
                    gs.deSwish   = juce::jlimit (0.0f, 100.0f, static_cast<float> (jsonSpec.getProperty ("deSwish",   60.0f)));
                    gs.bleedGate = juce::jlimit (0.0f, 100.0f, static_cast<float> (jsonSpec.getProperty ("bleedGate", 20.0f)));
                    gs.scDuck    = juce::jlimit (0.0f, 100.0f, static_cast<float> (jsonSpec.getProperty ("scDuck",    0.0f)));
                    gs.punch     = juce::jlimit (0.0f, 100.0f, static_cast<float> (jsonSpec.getProperty ("punch",     35.0f)));
                    gs.warmth    = juce::jlimit (0.0f, 100.0f, static_cast<float> (jsonSpec.getProperty ("warmth",    30.0f)));
                    gs.air       = juce::jlimit (0.0f, 100.0f, static_cast<float> (jsonSpec.getProperty ("air",       25.0f)));
                    gs.width     = juce::jlimit (0.0f, 100.0f, static_cast<float> (jsonSpec.getProperty ("width",     30.0f)));
                    gs.outTrim   = juce::jlimit (-12.0f, 6.0f, static_cast<float> (jsonSpec.getProperty ("outTrim",  -3.0f)));
                    gs.summary   = "Gemini AI Pro Tuning Applied!";
                    safeThis->applyAISettings (gs);
                }
            }
        });
    }).detach();
}

void AutoStemFixProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xFF11151C));

    g.setColour (juce::Colour (0xFF181E28));
    g.fillRoundedRectangle (12.0f, 10.0f, static_cast<float> (getWidth() - 24), 98.0f, 6.0f);

    g.setColour (juce::Colour (0xFF151C26));
    g.fillRoundedRectangle (12.0f, 114.0f, static_cast<float> (getWidth() - 24), 66.0f, 6.0f);
    g.setColour (juce::Colour (0xFF0EA5E9).withAlpha (0.35f));
    g.drawRoundedRectangle (12.0f, 114.0f, static_cast<float> (getWidth() - 24), 66.0f, 6.0f, 1.0f);

    g.setColour (juce::Colour (0xFF181E28));
    g.fillRoundedRectangle (12.0f, 188.0f, static_cast<float> (getWidth() - 24), 138.0f, 6.0f);
    g.fillRoundedRectangle (12.0f, 334.0f, static_cast<float> (getWidth() - 24), 138.0f, 6.0f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText ("AUTO STEM FIX PRO AI  |  6-STEM EDITION", 22, 16, 360, 22, juce::Justification::left);
}

void AutoStemFixProcessorEditor::resized()
{
    lockStemButton.setBounds (getWidth() - 320, 14, 104, 26);
    limiterButton.setBounds  (getWidth() - 212, 14, 102, 26);
    bypassButton.setBounds   (getWidth() - 106, 14, 86, 26);

    const int btnWidth  = 113;
    const int btnHeight = 28;
    const int btnGap    = 7;
    const int startX    = 22;

    for (size_t i = 0; i < modeButtons.size(); ++i)
        modeButtons[i].setBounds (startX + static_cast<int> (i) * (btnWidth + btnGap), 48, btnWidth, btnHeight);

    statusLabel.setBounds (22, 82, getWidth() - 44, 20);

    aiListenButton.setBounds      (22, 124, 178, 28);
    aiPromptBox.setBounds         (208, 124, 280, 28);
    geminiKeyBox.setBounds        (494, 124, 152, 28);
    aiPromptApplyButton.setBounds (652, 124, 86, 28);

    const int cols  = 5;
    const int areaX = 20;
    const int areaW = getWidth() - 40;
    const int colW  = areaW / cols;

    for (int i = 0; i < kNumKnobs; ++i)
    {
        const int row  = i / cols;
        const int col  = i % cols;
        const int x    = areaX + col * colW;
        const int topY = (row == 0) ? 196 : 342;

        labels[i].setBounds  (x, topY, colW, 18);
        sliders[i].setBounds (x + (colW - 94) / 2, topY + 20, 94, 106);
    }
}
