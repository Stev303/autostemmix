#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>
#include <cmath>
#include <algorithm>

struct BiquadFilter
{
    void reset() noexcept
    {
        z1 = 0.0f;
        z2 = 0.0f;
    }

    void setHighPass (double sampleRate, float freq, float q) noexcept
    {
        freq = std::clamp (freq, 10.0f, static_cast<float> (sampleRate) * 0.48f);
        const float w0 = juce::MathConstants<float>::twoPi * freq / static_cast<float> (sampleRate);
        const float cosW0 = std::cos (w0);
        const float alpha = std::sin (w0) / (2.0f * q);
        const float invA0 = 1.0f / (1.0f + alpha);

        b0 = ((1.0f + cosW0) * 0.5f) * invA0;
        b1 = -(1.0f + cosW0) * invA0;
        b2 = b0;
        a1 = (-2.0f * cosW0) * invA0;
        a2 = (1.0f - alpha) * invA0;
    }

    void setLowPass (double sampleRate, float freq, float q) noexcept
    {
        freq = std::clamp (freq, 20.0f, static_cast<float> (sampleRate) * 0.48f);
        const float w0 = juce::MathConstants<float>::twoPi * freq / static_cast<float> (sampleRate);
        const float cosW0 = std::cos (w0);
        const float alpha = std::sin (w0) / (2.0f * q);
        const float invA0 = 1.0f / (1.0f + alpha);

        b0 = ((1.0f - cosW0) * 0.5f) * invA0;
        b1 = (1.0f - cosW0) * invA0;
        b2 = b0;
        a1 = (-2.0f * cosW0) * invA0;
        a2 = (1.0f - alpha) * invA0;
    }

    void setBandPass (double sampleRate, float freq, float q) noexcept
    {
        freq = std::clamp (freq, 20.0f, static_cast<float> (sampleRate) * 0.48f);
        const float w0 = juce::MathConstants<float>::twoPi * freq / static_cast<float> (sampleRate);
        const float cosW0 = std::cos (w0);
        const float alpha = std::sin (w0) / (2.0f * q);
        const float invA0 = 1.0f / (1.0f + alpha);

        b0 = alpha * invA0;
        b1 = 0.0f;
        b2 = -alpha * invA0;
        a1 = (-2.0f * cosW0) * invA0;
        a2 = (1.0f - alpha) * invA0;
    }

    void setPeak (double sampleRate, float freq, float q, float gainDb) noexcept
    {
        freq = std::clamp (freq, 20.0f, static_cast<float> (sampleRate) * 0.48f);
        const float w0 = juce::MathConstants<float>::twoPi * freq / static_cast<float> (sampleRate);
        const float cosW0 = std::cos (w0);
        const float alpha = std::sin (w0) / (2.0f * q);
        const float A = std::pow (10.0f, gainDb * 0.025f);
        const float invA0 = 1.0f / (1.0f + alpha / A);

        b0 = (1.0f + alpha * A) * invA0;
        b1 = (-2.0f * cosW0) * invA0;
        b2 = (1.0f - alpha * A) * invA0;
        a1 = b1;
        a2 = (1.0f - alpha / A) * invA0;
    }

    void setHighShelf (double sampleRate, float freq, float gainDb) noexcept
    {
        freq = std::clamp (freq, 100.0f, static_cast<float> (sampleRate) * 0.48f);
        const float w0 = juce::MathConstants<float>::twoPi * freq / static_cast<float> (sampleRate);
        const float cosW0 = std::cos (w0);
        const float sinW0 = std::sin (w0);
        const float A = std::pow (10.0f, gainDb * 0.025f);
        const float beta = std::sqrt (A) * 1.41421356f;
        const float invA0 = 1.0f / ((A + 1.0f) - (A - 1.0f) * cosW0 + beta * sinW0);

        b0 = (A * ((A + 1.0f) + (A - 1.0f) * cosW0 + beta * sinW0)) * invA0;
        b1 = (-2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosW0)) * invA0;
        b2 = (A * ((A + 1.0f) + (A - 1.0f) * cosW0 - beta * sinW0)) * invA0;
        a1 = (2.0f * ((A - 1.0f) - (A + 1.0f) * cosW0)) * invA0;
        a2 = ((A + 1.0f) - (A - 1.0f) * cosW0 - beta * sinW0) * invA0;
    }

    void setPeakFast (float cosW0, float sinW0, float invTwoQ, float gainDb) noexcept
    {
        const float alpha = sinW0 * invTwoQ;
        const float u = gainDb * 0.0575646273f;
        const float A = 1.0f + u * (1.0f + u * (0.5f + u * (0.16666667f + u * 0.04166667f)));
        const float invA0 = 1.0f / (1.0f + alpha / A);

        b0 = (1.0f + alpha * A) * invA0;
        b1 = (-2.0f * cosW0) * invA0;
        b2 = (1.0f - alpha * A) * invA0;
        a1 = b1;
        a2 = (1.0f - alpha / A) * invA0;
    }

    float processSample (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;

        if (std::abs (z1) < 1.0e-15f) z1 = 0.0f;
        if (std::abs (z2) < 1.0e-15f) z2 = 0.0f;
        return y;
    }

    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;
};

struct AIRecommendedSettings
{
    int detectedStemMode = 0;
    float bleedCut = 50.0f;
    float deMud = 35.0f;
    float deSwish = 60.0f;
    float bleedGate = 20.0f;
    float scDuck = 0.0f;
    float punch = 35.0f;
    float warmth = 30.0f;
    float air = 25.0f;
    float width = 30.0f;
    float outTrim = -3.0f;
    bool validSignal = false;
    juce::String summary;
};

class AutoStemFixProcessor : public juce::AudioProcessor
{
public:
    AutoStemFixProcessor();
    ~AutoStemFixProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static constexpr float kAIListenSeconds = 10.0f;

    void startAIListening();
    void cancelAIListening();
    int getAIListenState() const noexcept { return aiListenState.load (std::memory_order_acquire); }
    int getAICollectedSamples() const noexcept { return aiCollectedSamplesAtomic.load (std::memory_order_acquire); }
    float getAIListenRemainingSeconds() const noexcept;
    bool hasEnoughSamplesForEarlyApply() const noexcept;
    AIRecommendedSettings computeAISettingsFromListen (bool lockCurrentStem);

    juce::String savedPromptText;
    juce::String savedGeminiApiKey;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    struct ChannelDSP
    {
        BiquadFilter hpfStage1;
        BiquadFilter hpfStage2;
        BiquadFilter lpfStage;
        BiquadFilter mudCutFilter;
        BiquadFilter swishDetectorBandpass;
        BiquadFilter swishDynamicCut;
        BiquadFilter scDuckFilter;
        BiquadFilter airShelfFilter;

        float swishEnv = 0.0f;
        float broadbandEnv = 0.0f;
        float gateEnv = 0.0f;
        float gateGain = 1.0f;
        float fastEnv = 0.0f;
        float slowEnv = 0.0f;
    };

    std::vector<ChannelDSP> channelStates;
    double currentSampleRate = 44100.0;

    BiquadFilter aiSubFilter;
    BiquadFilter aiMudFilter;
    BiquadFilter aiMidFilter;
    BiquadFilter aiHighFilter;

    // 0 = Idle, 1 = Listening, 2 = Ready
    std::atomic<int> aiListenState { 0 };
    std::atomic<int> aiCollectedSamplesAtomic { 0 };
    int aiTargetSamples = 441000;
    int aiCollectedSamples = 0;
    double aiTotalEnergy = 0.0;
    double aiSubEnergy = 0.0;
    double aiMudEnergy = 0.0;
    double aiMidEnergy = 0.0;
    double aiHighEnergy = 0.0;
    double aiSideEnergy = 0.0;
    float aiPeakAbs = 0.0f;
    float aiMaxSwishRatio = 0.0f;
    float aiMinFrameRms = 1.0f;
    float aiMaxFrameRms = 0.0f;
    float aiPrevFrameRms = 0.0f;
    double aiFluxAccum = 0.0;
    int aiFrameCount = 0;
    int aiHopCounter = 0;
    int aiHopTarget = 480;
    double aiHopSqAccum = 0.0;

    int cachedStemMode = -1;
    float cachedBleedAmt = -1.0f;
    float cachedMudAmt = -1.0f;
    float cachedAirAmt = -1.0f;

    float swishFreq = 6500.0f;
    float swishCosW0 = 0.0f;
    float swishSinW0 = 0.0f;
    float swishInvTwoQ = 0.28f;

    float scCosW0 = 0.0f;
    float scSinW0 = 0.0f;
    float scInvTwoQ = 0.45f;
    float scEnv = 0.0f;

    float punchScale = 0.55f;
    float widthScale = 0.50f;
    float airScale = 1.0f;

    float swishAtt = 0.99f, swishRel = 0.999f;
    float gateAtt  = 0.98f, gateRel  = 0.999f;
    float fastAtt  = 0.98f, fastRel  = 0.999f;
    float slowAtt  = 0.99f, slowRel  = 0.999f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoStemFixProcessor)
};
