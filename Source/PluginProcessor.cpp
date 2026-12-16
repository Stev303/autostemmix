#include "PluginProcessor.h"
#include "PluginEditor.h"

AutoStemFixProcessor::AutoStemFixProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                        .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout AutoStemFixProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "stemMode", 1 }, "Stem Mode",
        juce::StringArray { "Vocal", "Drums", "Bass", "Guitar", "Piano", "Other" }, 0));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bypass", 1 }, "Bypass", false));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "limiter", 1 }, "Safety Limiter", true));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "lockStem", 1 }, "Lock Stem Mode", false));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "bleedCut", 1 }, "Bleed Cut",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "deMud", 1 }, "De-Mud",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "deSwish", 1 }, "De-Swish",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 60.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "bleedGate", 1 }, "Bleed Gate",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 20.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "scDuck", 1 }, "Sidechain Duck",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "punch", 1 }, "Punch",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "warmth", 1 }, "Warmth",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "air", 1 }, "Air",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "width", 1 }, "Stereo Width",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "outTrim", 1 }, "Output Trim",
        juce::NormalisableRange<float> (-12.0f, 6.0f, 0.1f), -3.0f));

    return { params.begin(), params.end() };
}

void AutoStemFixProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = (sampleRate > 0.0) ? sampleRate : 44100.0;
    const int numChannels = getMainBusNumOutputChannels();
    channelStates.resize (static_cast<size_t> (std::max (2, numChannels)));

    for (auto& ch : channelStates)
    {
        ch.hpfStage1.reset();
        ch.hpfStage2.reset();
        ch.lpfStage.reset();
        ch.mudCutFilter.reset();
        ch.swishDetectorBandpass.reset();
        ch.swishDynamicCut.reset();
        ch.scDuckFilter.reset();
        ch.airShelfFilter.reset();

        ch.swishEnv = 0.0f;
        ch.broadbandEnv = 0.0f;
        ch.gateEnv = 0.0f;
        ch.gateGain = 1.0f;
        ch.fastEnv = 0.0f;
        ch.slowEnv = 0.0f;
    }

    scEnv = 0.0f;

    aiSubFilter.reset();
    aiMudFilter.reset();
    aiMidFilter.reset();
    aiHighFilter.reset();
    aiSubFilter.setBandPass  (currentSampleRate, 65.0f,   0.9f);
    aiMudFilter.setBandPass  (currentSampleRate, 260.0f,  1.1f);
    aiMidFilter.setBandPass  (currentSampleRate, 1400.0f, 0.8f);
    aiHighFilter.setBandPass (currentSampleRate, 6200.0f, 1.1f);

    aiTargetSamples = static_cast<int> (currentSampleRate * static_cast<double> (kAIListenSeconds));
    aiHopTarget = std::max (64, static_cast<int> (currentSampleRate * 0.01));

    const float sr = static_cast<float> (currentSampleRate);
    swishAtt = std::exp (-1.0f / (sr * 0.004f));
    swishRel = std::exp (-1.0f / (sr * 0.065f));
    gateAtt  = std::exp (-1.0f / (sr * 0.002f));
    gateRel  = std::exp (-1.0f / (sr * 0.110f));
    fastAtt  = std::exp (-1.0f / (sr * 0.002f));
    fastRel  = std::exp (-1.0f / (sr * 0.035f));
    slowAtt  = std::exp (-1.0f / (sr * 0.025f));
    slowRel  = std::exp (-1.0f / (sr * 0.140f));

    const float scFreq = std::clamp (2500.0f, 100.0f, sr * 0.48f);
    const float w0Sc = juce::MathConstants<float>::twoPi * scFreq / sr;
    scCosW0 = std::cos (w0Sc);
    scSinW0 = std::sin (w0Sc);
    scInvTwoQ = 0.5f / 1.15f;

    cachedStemMode = -1;
    cachedBleedAmt = -1.0f;
    cachedMudAmt   = -1.0f;
    cachedAirAmt   = -1.0f;
}

void AutoStemFixProcessor::releaseResources() {}

bool AutoStemFixProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainInputChannelSet() != mainOut)
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto scIn = layouts.inputBuses[1];
        if (! scIn.isDisabled()
            && scIn != juce::AudioChannelSet::mono()
            && scIn != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

void AutoStemFixProcessor::startAIListening()
{
    aiListenState.store (0, std::memory_order_release);

    aiSubFilter.reset();
    aiMudFilter.reset();
    aiMidFilter.reset();
    aiHighFilter.reset();

    aiTargetSamples = static_cast<int> (currentSampleRate * static_cast<double> (kAIListenSeconds));
    aiCollectedSamples = 0;
    aiCollectedSamplesAtomic.store (0, std::memory_order_release);
    aiTotalEnergy = 0.0;
    aiSubEnergy = 0.0;
    aiMudEnergy = 0.0;
    aiMidEnergy = 0.0;
    aiHighEnergy = 0.0;
    aiSideEnergy = 0.0;
    aiPeakAbs = 0.0f;
    aiMaxSwishRatio = 0.0f;
    aiMinFrameRms = 1.0f;
    aiMaxFrameRms = 0.0f;
    aiPrevFrameRms = 0.0f;
    aiFluxAccum = 0.0;
    aiFrameCount = 0;
    aiHopCounter = 0;
    aiHopSqAccum = 0.0;

    aiListenState.store (1, std::memory_order_release);
}

void AutoStemFixProcessor::cancelAIListening()
{
    aiListenState.store (0, std::memory_order_release);
}

float AutoStemFixProcessor::getAIListenRemainingSeconds() const noexcept
{
    const int collected = aiCollectedSamplesAtomic.load (std::memory_order_acquire);
    const float sr = static_cast<float> (std::max (1.0, currentSampleRate));
    const float elapsed = static_cast<float> (collected) / sr;
    return std::max (0.0f, kAIListenSeconds - elapsed);
}

bool AutoStemFixProcessor::hasEnoughSamplesForEarlyApply() const noexcept
{
    const int collected = aiCollectedSamplesAtomic.load (std::memory_order_acquire);
    return (collected >= static_cast<int> (currentSampleRate * 0.4) && aiTotalEnergy > 1.0e-7);
}

AIRecommendedSettings AutoStemFixProcessor::computeAISettingsFromListen (bool lockCurrentStem)
{
    AIRecommendedSettings out;
    aiListenState.store (0, std::memory_order_release);

    const int samplesAnalyzed = aiCollectedSamplesAtomic.load (std::memory_order_acquire);

    if (samplesAnalyzed < 1024 || aiTotalEnergy < 1.0e-8)
    {
        out.validSignal = false;
        out.summary = "AI: Audio hening! Play lagu di DAW dulu lalu klik AI AUTO-SET (10s).";
        return out;
    }

    out.validSignal = true;

    const double invSamples = 1.0 / static_cast<double> (samplesAnalyzed);
    const float meanTotal = static_cast<float> (aiTotalEnergy * invSamples) + 1.0e-12f;
    const float rms = std::sqrt (meanTotal);

    const float rSub  = static_cast<float> (aiSubEnergy  * invSamples) / meanTotal;
    const float rMud  = static_cast<float> (aiMudEnergy  * invSamples) / meanTotal;
    const float rMid  = static_cast<float> (aiMidEnergy  * invSamples) / meanTotal;
    const float rHigh = static_cast<float> (aiHighEnergy * invSamples) / meanTotal;
    const float rSide = static_cast<float> (aiSideEnergy * invSamples) / meanTotal;

    const float crest = aiPeakAbs / (rms + 1.0e-7f);
    const float avgFlux = (aiFrameCount > 1)
                              ? static_cast<float> (aiFluxAccum / static_cast<double> (aiFrameCount - 1)) / (rms + 1.0e-7f)
                              : 0.02f;
    const float rawNoiseFloor = (aiMaxFrameRms > 1.0e-5f) ? (aiMinFrameRms / aiMaxFrameRms) : 0.0f;
    const float effectiveNoiseFloor = (rawNoiseFloor <= 0.45f)
                                          ? rawNoiseFloor
                                          : std::max (0.0f, 0.45f - (rawNoiseFloor - 0.45f) * 1.5f);

    int stem = static_cast<int> (apvts.getRawParameterValue ("stemMode")->load());
    if (! lockCurrentStem)
    {
        if (rSub > 0.58f && rMid < 0.14f && crest < 4.5f)
            stem = 2; // BASS
        else if (rSub > 0.24f && crest >= 4.4f)
            stem = 1; // DRUMS
        else if (crest >= 5.6f && avgFlux >= 0.045f && rSub < 0.24f)
            stem = 3; // GUITAR
        else if (crest >= 3.9f && rSub >= 0.07f && rSub < 0.30f && avgFlux < 0.055f)
            stem = 4; // PIANO
        else if (rMid >= 0.26f && avgFlux >= 0.032f && rSide < 0.28f)
            stem = 0; // VOCAL
        else
            stem = 5; // OTHER
    }
    out.detectedStemMode = stem;

    const float peakDb = juce::Decibels::gainToDecibels (std::max (aiPeakAbs, 1.0e-4f));
    out.outTrim = std::clamp (-9.0f - peakDb, -12.0f, 6.0f);

    out.deMud = std::clamp (12.0f + rMud * 135.0f, 10.0f, 80.0f);
    out.deSwish = std::clamp (25.0f + std::max (0.0f, aiMaxSwishRatio - 0.10f) * 165.0f, 25.0f, 92.0f);

    if (stem == 2)
    {
        out.bleedCut  = std::clamp (45.0f + rHigh * 140.0f, 40.0f, 85.0f);
        out.bleedGate = std::clamp (effectiveNoiseFloor * 60.0f, 0.0f, 25.0f);
    }
    else if (stem == 1)
    {
        out.bleedCut  = 35.0f;
        out.bleedGate = std::clamp (15.0f + effectiveNoiseFloor * 95.0f, 10.0f, 55.0f);
    }
    else if (stem == 0)
    {
        out.bleedCut  = std::clamp (45.0f + rSub * 180.0f, 45.0f, 85.0f);
        out.bleedGate = std::clamp (18.0f + effectiveNoiseFloor * 115.0f, 15.0f, 65.0f);
    }
    else
    {
        out.bleedCut  = std::clamp (38.0f + rSub * 150.0f, 35.0f, 80.0f);
        out.bleedGate = std::clamp (effectiveNoiseFloor * 80.0f, 0.0f, 40.0f);
    }

    const float targetCrest = (stem == 1) ? 7.2f : (stem == 3 || stem == 4) ? 5.5f : 4.2f;
    const float crestDeficit = std::max (0.0f, targetCrest - crest);
    out.punch = std::clamp (22.0f + crestDeficit * 14.0f, 15.0f, 75.0f);

    const float bodyRatio = rSub + rMud;
    out.warmth = std::clamp (48.0f - bodyRatio * 55.0f, 15.0f, 60.0f);

    out.air = (stem == 2) ? 0.0f : std::clamp (45.0f - rHigh * 160.0f, 10.0f, 55.0f);

    if (stem == 2)
        out.width = 0.0f;
    else if (stem == 0)
        out.width = std::clamp (25.0f - rSide * 40.0f, 5.0f, 25.0f);
    else
        out.width = std::clamp (65.0f - rSide * 95.0f, 15.0f, 75.0f);

    out.scDuck = (stem >= 3) ? 35.0f : 0.0f;

    const float secAnalyzed = static_cast<float> (samplesAnalyzed) / static_cast<float> (std::max (1.0, currentSampleRate));
    static const char* stemNames[6] = { "VOCAL", "DRUMS", "BASS", "GUITAR", "PIANO", "OTHER" };
    out.summary = "AI [" + juce::String (stemNames[stem]) + " | " + juce::String (secAnalyzed, 1) + "s]: Peak "
                  + juce::String (peakDb, 1) + " dB -> Trim " + juce::String (out.outTrim, 1)
                  + " dB | De-Swish " + juce::String (static_cast<int> (out.deSwish)) + "%";
    return out;
}

void AutoStemFixProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto mainIO = getBusBuffer (buffer, false, 0);
    const int numChannels = mainIO.getNumChannels();
    const int numSamples  = mainIO.getNumSamples();

    if (numSamples == 0 || numChannels == 0 || channelStates.size() < static_cast<size_t> (numChannels))
        return;

    if (aiListenState.load (std::memory_order_acquire) == 1)
    {
        const float* inL = mainIO.getReadPointer (0);
        const float* inR = (numChannels > 1) ? mainIO.getReadPointer (1) : inL;

        for (int i = 0; i < numSamples; ++i)
        {
            const float mono = 0.5f * (inL[i] + inR[i]);
            const float side = 0.5f * (inL[i] - inR[i]);
            const float absM = std::abs (mono);

            if (absM > aiPeakAbs)
                aiPeakAbs = absM;

            const float sSub  = aiSubFilter.processSample (mono);
            const float sMud  = aiMudFilter.processSample (mono);
            const float sMid  = aiMidFilter.processSample (mono);
            const float sHigh = aiHighFilter.processSample (mono);

            aiTotalEnergy += static_cast<double> (mono * mono);
            aiSubEnergy   += static_cast<double> (sSub * sSub);
            aiMudEnergy   += static_cast<double> (sMud * sMud);
            aiMidEnergy   += static_cast<double> (sMid * sMid);
            aiHighEnergy  += static_cast<double> (sHigh * sHigh);
            aiSideEnergy  += static_cast<double> (side * side);

            aiHopSqAccum += static_cast<double> (mono * mono);
            aiHopCounter++;
            if (aiHopCounter >= aiHopTarget)
            {
                const float frameRms = std::sqrt (static_cast<float> (aiHopSqAccum / static_cast<double> (aiHopCounter)));
                if (frameRms > 1.0e-5f)
                {
                    if (frameRms < aiMinFrameRms) aiMinFrameRms = frameRms;
                    if (frameRms > aiMaxFrameRms) aiMaxFrameRms = frameRms;
                }
                if (aiFrameCount > 0 && frameRms > aiPrevFrameRms)
                    aiFluxAccum += static_cast<double> (frameRms - aiPrevFrameRms);

                aiPrevFrameRms = frameRms;
                aiFrameCount++;
                aiHopCounter = 0;
                aiHopSqAccum = 0.0;
            }

            aiCollectedSamples++;
            if (aiCollectedSamples >= aiTargetSamples)
            {
                aiCollectedSamplesAtomic.store (aiCollectedSamples, std::memory_order_release);
                aiListenState.store (2, std::memory_order_release);
                break;
            }
        }

        if (aiListenState.load (std::memory_order_acquire) == 1)
            aiCollectedSamplesAtomic.store (aiCollectedSamples, std::memory_order_release);
    }

    const bool isBypassed = apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    if (isBypassed)
        return;

    const bool limiterOn   = apvts.getRawParameterValue ("limiter")->load() > 0.5f;
    const int stemMode     = static_cast<int> (apvts.getRawParameterValue ("stemMode")->load());
    const float bleedAmt   = apvts.getRawParameterValue ("bleedCut")->load() * 0.01f;
    const float mudAmt     = apvts.getRawParameterValue ("deMud")->load() * 0.01f;
    const float deSwishAmt = apvts.getRawParameterValue ("deSwish")->load() * 0.01f;
    const float gateAmt    = apvts.getRawParameterValue ("bleedGate")->load() * 0.01f;
    const float scDuckAmt  = apvts.getRawParameterValue ("scDuck")->load() * 0.01f;
    const float punchAmt   = apvts.getRawParameterValue ("punch")->load() * 0.01f;
    const float warmthAmt  = apvts.getRawParameterValue ("warmth")->load() * 0.01f;
    const float airAmt     = apvts.getRawParameterValue ("air")->load() * 0.01f;
    const float widthAmt   = apvts.getRawParameterValue ("width")->load() * 0.01f;
    const float outTrimDb  = apvts.getRawParameterValue ("outTrim")->load();
    const float outGainLin = juce::Decibels::decibelsToGain (outTrimDb);

    if (stemMode != cachedStemMode
        || std::abs (bleedAmt - cachedBleedAmt) > 0.0005f
        || std::abs (mudAmt - cachedMudAmt) > 0.0005f
        || std::abs (airAmt - cachedAirAmt) > 0.0005f)
    {
        cachedStemMode = stemMode;
        cachedBleedAmt = bleedAmt;
        cachedMudAmt   = mudAmt;
        cachedAirAmt   = airAmt;

        float baseHpf = 85.0f;
        float baseLpf = 18000.0f;
        float mudFreq = 240.0f;
        float swishQ  = 1.6f;

        switch (stemMode)
        {
            case 0: // Vocal
                baseHpf    = 45.0f + bleedAmt * 75.0f;
                baseLpf    = 19500.0f - bleedAmt * 3000.0f;
                mudFreq    = 210.0f;
                swishFreq  = 6500.0f;
                swishQ     = 1.8f;
                punchScale = 0.55f;
                widthScale = 0.30f;
                airScale   = 0.85f;
                break;
            case 1: // Drums
                baseHpf    = 22.0f + bleedAmt * 20.0f;
                baseLpf    = 20000.0f - bleedAmt * 2000.0f;
                mudFreq    = 320.0f;
                swishFreq  = 7800.0f;
                swishQ     = 1.4f;
                punchScale = 1.35f;
                widthScale = 0.65f;
                airScale   = 1.00f;
                break;
            case 2: // Bass
                baseHpf    = 25.0f + bleedAmt * 17.0f;
                baseLpf    = 11500.0f - bleedAmt * 6500.0f;
                mudFreq    = 260.0f;
                swishFreq  = 3200.0f;
                swishQ     = 1.2f;
                punchScale = 0.85f;
                widthScale = 0.00f;
                airScale   = 0.00f;
                break;
            case 3: // Guitar
                baseHpf    = 65.0f + bleedAmt * 75.0f;
                baseLpf    = 17500.0f - bleedAmt * 3500.0f;
                mudFreq    = 240.0f;
                swishFreq  = 5800.0f;
                swishQ     = 1.6f;
                punchScale = 0.90f;
                widthScale = 1.15f;
                airScale   = 1.00f;
                break;
            case 4: // Piano
                baseHpf    = 35.0f + bleedAmt * 60.0f;
                baseLpf    = 19000.0f - bleedAmt * 3500.0f;
                mudFreq    = 235.0f;
                swishFreq  = 5200.0f;
                swishQ     = 1.7f;
                punchScale = 0.85f;
                widthScale = 1.25f;
                airScale   = 1.15f;
                break;
            case 5: // Other
            default:
                baseHpf    = 50.0f + bleedAmt * 80.0f;
                baseLpf    = 18500.0f - bleedAmt * 3500.0f;
                mudFreq    = 270.0f;
                swishFreq  = 6000.0f;
                swishQ     = 1.5f;
                punchScale = 0.75f;
                widthScale = 1.30f;
                airScale   = 1.10f;
                break;
        }

        const float clampedSwish = std::clamp (swishFreq, 20.0f, static_cast<float> (currentSampleRate) * 0.48f);
        const float w0 = juce::MathConstants<float>::twoPi * clampedSwish / static_cast<float> (currentSampleRate);
        swishCosW0 = std::cos (w0);
        swishSinW0 = std::sin (w0);
        swishInvTwoQ = 0.5f / swishQ;

        const float mudCutDb = -mudAmt * 6.5f;
        const float airBoostDb = airAmt * 3.5f * airScale;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            channelStates[ch].hpfStage1.setHighPass (currentSampleRate, baseHpf, 0.70710678f);
            channelStates[ch].hpfStage2.setHighPass (currentSampleRate, baseHpf, 0.70710678f);
            channelStates[ch].lpfStage.setLowPass   (currentSampleRate, baseLpf, 0.70710678f);
            channelStates[ch].mudCutFilter.setPeak  (currentSampleRate, mudFreq, 1.35f, mudCutDb);
            channelStates[ch].swishDetectorBandpass.setBandPass (currentSampleRate, clampedSwish, swishQ);
            channelStates[ch].airShelfFilter.setHighShelf (currentSampleRate, 10500.0f, airBoostDb);
        }
    }

    bool hasActiveSidechain = false;
    const float* scLeft = nullptr;
    const float* scRight = nullptr;
    if (scDuckAmt > 0.001f && getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto scBus = getBusBuffer (buffer, true, 1);
        if (scBus.getNumChannels() > 0 && scBus.getNumSamples() == numSamples)
        {
            hasActiveSidechain = true;
            scLeft = scBus.getReadPointer (0);
            scRight = (scBus.getNumChannels() > 1) ? scBus.getReadPointer (1) : scLeft;
        }
    }

    constexpr int subBlockSize = 64;
    const float warmthMix = warmthAmt * 0.65f;
    const float dryMix = 1.0f - warmthMix;
    const float drive = 1.0f + warmthAmt * 2.2f;
    const float gateThreshold = 0.0015f + gateAmt * gateAmt * 0.055f;
    const bool isListening = (aiListenState.load (std::memory_order_acquire) == 1);

    for (int startSample = 0; startSample < numSamples; startSample += subBlockSize)
    {
        const int blockLen = std::min (subBlockSize, numSamples - startSample);

        float scDuckDb = 0.0f;
        if (hasActiveSidechain)
        {
            for (int i = 0; i < blockLen; ++i)
            {
                const int idx = startSample + i;
                const float scSample = 0.5f * (std::abs (scLeft[idx]) + std::abs (scRight[idx]));
                scEnv = (scSample > scEnv)
                            ? (gateAtt * scEnv + (1.0f - gateAtt) * scSample)
                            : (gateRel * scEnv + (1.0f - gateRel) * scSample);
            }
            const float scExcess = std::max (0.0f, scEnv - 0.012f);
            scDuckDb = -std::min (6.0f, scExcess * 32.0f * scDuckAmt);
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& state = channelStates[ch];
            float* data = mainIO.getWritePointer (ch, startSample);

            const float swishRatio = state.swishEnv / (state.broadbandEnv + 1e-3f);
            if (isListening && swishRatio > aiMaxSwishRatio)
                aiMaxSwishRatio = swishRatio;

            const float excessRatio = std::max (0.0f, swishRatio - 0.12f);
            const float reductionDb = -std::min (10.0f, excessRatio * 19.0f * deSwishAmt);

            state.swishDynamicCut.setPeakFast (swishCosW0, swishSinW0, swishInvTwoQ, reductionDb);
            state.scDuckFilter.setPeakFast (scCosW0, scSinW0, scInvTwoQ, scDuckDb);

            for (int i = 0; i < blockLen; ++i)
            {
                float x = data[i];

                // 1. Bleed Cleanup & Low-Mid De-Mud
                x = state.hpfStage1.processSample (x);
                x = state.hpfStage2.processSample (x);
                x = state.lpfStage.processSample (x);
                if (mudAmt > 0.001f)
                    x = state.mudCutFilter.processSample (x);

                // 2. Smooth Bleed Gate / Downward Expander
                if (gateAmt > 0.001f)
                {
                    const float absG = std::abs (x);
                    state.gateEnv = (absG > state.gateEnv)
                                        ? (gateAtt * state.gateEnv + (1.0f - gateAtt) * absG)
                                        : (gateRel * state.gateEnv + (1.0f - gateRel) * absG);

                    float targetGate = 1.0f;
                    if (state.gateEnv < gateThreshold)
                    {
                        const float ratio = state.gateEnv / (gateThreshold + 1e-6f);
                        targetGate = std::max (0.06f, ratio * ratio);
                    }
                    state.gateGain = 0.992f * state.gateGain + 0.008f * targetGate;
                    x *= state.gateGain;
                }

                // 3. Level-Independent Spectral Dynamic De-Swish
                const float absClean = std::abs (x);
                const float sidechainBand = std::abs (state.swishDetectorBandpass.processSample (x));

                state.swishEnv = (sidechainBand > state.swishEnv)
                                     ? (swishAtt * state.swishEnv + (1.0f - swishAtt) * sidechainBand)
                                     : (swishRel * state.swishEnv + (1.0f - swishRel) * sidechainBand);

                state.broadbandEnv = (absClean > state.broadbandEnv)
                                         ? (swishAtt * state.broadbandEnv + (1.0f - swishAtt) * absClean)
                                         : (swishRel * state.broadbandEnv + (1.0f - swishRel) * absClean);

                x = state.swishDynamicCut.processSample (x);

                // 4. External Sidechain Vocal-Pocket Ducking
                if (scDuckDb < -0.05f)
                    x = state.scDuckFilter.processSample (x);

                // 5. Level-Independent Transient Punch Restorer
                const float absX = std::abs (x);
                state.fastEnv = (absX > state.fastEnv)
                                    ? (fastAtt * state.fastEnv + (1.0f - fastAtt) * absX)
                                    : (fastRel * state.fastEnv + (1.0f - fastRel) * absX);
                state.slowEnv = (absX > state.slowEnv)
                                    ? (slowAtt * state.slowEnv + (1.0f - slowAtt) * absX)
                                    : (slowRel * state.slowEnv + (1.0f - slowRel) * absX);

                const float transientDiff = std::max (0.0f, state.fastEnv - state.slowEnv);
                const float normTransient = transientDiff / (state.slowEnv + 1e-4f);
                const float punchGain = 1.0f + (normTransient * 0.45f * punchAmt * punchScale);
                x *= std::min (punchGain, 2.0f);

                // 6. Fast Rational Tube Warmth & Harmonic Air Shelf
                if (warmthAmt > 0.001f)
                {
                    const float d = std::clamp (x * drive, -3.0f, 3.0f);
                    const float d2 = d * d;
                    const float wet = d * (27.0f + d2) / (27.0f + 9.0f * d2);
                    x = x * dryMix + wet * warmthMix;
                }

                if (airAmt > 0.001f && airScale > 0.001f)
                    x = state.airShelfFilter.processSample (x);

                data[i] = x;
            }
        }

        // 7. Mid/Side Stereo Width Enhancer & Final Output Trim + Safety Limiter
        if (numChannels >= 2 && widthAmt > 0.001f && widthScale > 0.001f)
        {
            float* left  = mainIO.getWritePointer (0, startSample);
            float* right = mainIO.getWritePointer (1, startSample);
            const float sideGain = 1.0f + (widthAmt * widthScale * 0.85f);

            for (int i = 0; i < blockLen; ++i)
            {
                const float mid  = 0.5f * (left[i] + right[i]);
                const float side = 0.5f * (left[i] - right[i]) * sideGain;
                left[i]  = mid + side;
                right[i] = mid - side;
            }
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = mainIO.getWritePointer (ch, startSample);
            for (int i = 0; i < blockLen; ++i)
            {
                float out = data[i] * outGainLin;
                if (limiterOn)
                {
                    const float absOut = std::abs (out);
                    if (absOut > 0.85f)
                    {
                        const float over = absOut - 0.85f;
                        const float limited = 0.85f + (over / (1.0f + over * 10.0f)) * 0.10f;
                        out = (out >= 0.0f) ? limited : -limited;
                    }
                }
                data[i] = out;
            }
        }
    }
}

juce::AudioProcessorEditor* AutoStemFixProcessor::createEditor()
{
    return new AutoStemFixProcessorEditor (*this);
}

void AutoStemFixProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("savedPromptText", savedPromptText, nullptr);
    state.setProperty ("savedGeminiApiKey", savedGeminiApiKey, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AutoStemFixProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*xmlState);
        savedPromptText = tree.getProperty ("savedPromptText", "").toString();
        savedGeminiApiKey = tree.getProperty ("savedGeminiApiKey", "").toString();
        apvts.replaceState (tree);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AutoStemFixProcessor();
}
