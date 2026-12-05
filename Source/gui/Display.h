#pragma once
#include "Widgets.h"
#include <juce_dsp/juce_dsp.h>

class LumnAudioProcessor;

namespace lumn::ui
{
/** The GRAIN CLOUD: the sound LUMN is reading from, the read window, and every grain as a dot.
    SPECTRUM shows what comes out instead. Drop a sound file here to load it for SAMPLE mode. */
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
    /** Opens the file picker for SAMPLE mode. */
    void chooseFile();
    /** LOAD SOUND's menu: a file of your own, or one of the built-in sounds. */
    void showLoadMenu (bool atMouse);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    /** Unloads the sound SAMPLE mode plays. */
    void clearSound();

private:
    void paintCloud (juce::Graphics&, juce::Rectangle<float> area);
    void paintSpectrum (juce::Graphics&, juce::Rectangle<float> area);
    void showError (const juce::String& message);
    bool sampleMode() const;

    LumnAudioProcessor& proc;
    juce::TextButton cloudBtn { "CLOUD" }, specBtn { "SPECTRUM" }, loadBtn { "LOAD SOUND" }, clearBtn { "CLEAR" };
    ParamToggle stopBtn, followBtn;
    bool running = true, waitingForHost = false, stopped = false;
    int view = 0;
    bool dragOver = false;

    std::vector<float> overview;
    float overviewSeconds = 0.0f;
    struct Dot { float x, y, r, a; bool rev; };
    std::vector<Dot> dots;
    float centre = 0.7f, spread = 0.0f, filled = 0.0f;
    bool frozen = false, sample = false;
    juce::String sampleName, keysText;

    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> fifo = std::vector<float> ((size_t) fftSize, 0.0f), fftData = std::vector<float> ((size_t) fftSize * 2, 0.0f);
    int fifoPos = 0;
    std::array<float, 160> bands {};

    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace lumn::ui
