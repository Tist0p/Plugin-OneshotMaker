#include "PluginEditor.h"

OneShotForgeAudioProcessorEditor::OneShotForgeAudioProcessorEditor(OneShotForgeAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor(p),
      webView(juce::WebBrowserComponent::Options{}
                  .withBackend(juce::WebBrowserComponent::Options::Backend::webview2))
{
    addAndMakeVisible(webView);
    addAndMakeVisible(dragToFlButton);

    // En développement local dans Zed : pointe vers le serveur Vite de ui/ (ou ressources embarquées en Release)
    webView.goToURL("http://localhost:3000");

    dragToFlButton.onClick = [this] { startExternalDragToFlStudio(); };

    setSize(1120, 760);
}

void OneShotForgeAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff121417));
}

void OneShotForgeAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    dragToFlButton.setBounds(area.removeFromBottom(42).reduced(12, 6));
    webView.setBounds(area);
}

void OneShotForgeAudioProcessorEditor::startExternalDragToFlStudio()
{
    const auto wavFile = audioProcessor.exportCurrentTempWav("oneshot_kick_fl");
    if (wavFile.existsAsFile())
    {
        // Déclenche le vrai glisser-déposer OS natif vers le Channel Rack / la Playlist de FL Studio
        juce::DragAndDropContainer::performExternalDragDropOfFiles(
            juce::StringArray(wavFile.getFullPathName()),
            false,
            this);
    }
}
