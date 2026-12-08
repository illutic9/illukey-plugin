#include "PluginProcessor.h"
#include "PluginEditor.h"

IllukeyAudioProcessor::IllukeyAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    setLatencySamples (0);
}

IllukeyAudioProcessor::~IllukeyAudioProcessor() = default;

void IllukeyAudioProcessor::prepareToPlay (double, int)
{
    setLatencySamples (0);
}

void IllukeyAudioProcessor::releaseResources() {}

bool IllukeyAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono()
        && mainOut != juce::AudioChannelSet::stereo())
        return false;

    return mainOut == layouts.getMainInputChannelSet();
}

void IllukeyAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();

    // Pass-through thuần: không xử lý audio, không cấp phát, không lock.
    const auto totalIn  = getTotalNumInputChannels();
    const auto totalOut = getTotalNumOutputChannels();
    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

juce::AudioProcessorEditor* IllukeyAudioProcessor::createEditor()
{
    return new IllukeyAudioProcessorEditor (*this);
}

void IllukeyAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    model.getState (destData);
}

void IllukeyAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    model.setState (data, sizeInBytes);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new IllukeyAudioProcessor();
}
