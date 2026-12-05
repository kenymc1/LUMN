#pragma once
#include "Widgets.h"
#include <juce_dsp/juce_dsp.h>

class LumnAudioProcessor;

namespace lumn::ui
{
/** The GRAIN CLOUD: the sound LUMN reads, where it reads it, and every grain as a dot on its note's lane.
    SPECTRUM shows what comes out instead. Drop a sound file here to play it. */
class Display final : public juce::Component,
                      public juce::FileDragAndDropTarget,
                      public juce::SettableTooltipClient
{
public:
    explicit Display (LumnAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void update();
    void setView (int v);
    int getView() const { return view; }
    /** Opens the file picker for a sound of your own. */
    void chooseFile();

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    void paintCloud (juce::Graphics&, juce::Rectangle<float> area);
    void paintSpectrum (juce::Graphics&, juce::Rectangle<float> area);
    void showError (const juce::String& message);

    LumnAudioProcessor& proc;
    juce::TextButton cloudBtn { "CLOUD" }, specBtn { "SPECTRUM" }, loadBtn { "LOAD YOUR OWN" };
    int view = 0;
    bool dragOver = false;

    std::vector<float> overview;
    float overviewSeconds = 0.0f;
    /** A grain seen on one frame: where it read, its note, how loud and how long. Kept for a few frames as a trail. */
    struct Dot { float x; int note; float a, size; };
    std::vector<std::vector<Dot>> trail;   // newest first
    std::vector<int> lanes;                // the notes shown, highest first
    float centre = 0.3f, spread = 0.0f, scan = 0.0f;
    int engineMode = 0;
    juce::String sampleName, playingText;

    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> fifo = std::vector<float> ((size_t) fftSize, 0.0f), fftData = std::vector<float> ((size_t) fftSize * 2, 0.0f);
    int fifoPos = 0;
    std::array<float, 160> bands {};

    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace lumn::ui
