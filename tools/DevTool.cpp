#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "core/Engine.h"
#include "core/FileTags.h"
#include "core/UpdateChecker.h"

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    juce::String mode = (argc > 1) ? juce::String (argv[1]) : "snapshot";

    if (mode == "snapshot")
    {
        juce::File outDir = (argc > 2) ? juce::File (argv[2])
                                       : juce::File::getCurrentWorkingDirectory().getChildFile ("scratch");
        outDir.createDirectory();

        IllukeyAudioProcessor proc;
        auto* ed = dynamic_cast<IllukeyAudioProcessorEditor*> (proc.createEditor());
        jassert (ed != nullptr);
        std::unique_ptr<IllukeyAudioProcessorEditor> editor (ed);

        auto savePng = [&] (const juce::String& name)
        {
            auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
            juce::PNGImageFormat png;
            auto f = outDir.getChildFile (name);
            f.deleteFile();
            juce::FileOutputStream fos (f);
            png.writeImageToStream (img, fos);
            std::cout << "Saved " << f.getFullPathName() << " (" << img.getWidth() << "x" << img.getHeight() << ")\n";
        };

        // 1) Main screen
        savePng ("ui_main.png");

        // 2) Analyzing state
        editor->setPreviewState (illukey::MascotState::analyzing, false);
        savePng ("ui_analyzing.png");

        // 3) Happy state
        editor->setPreviewState (illukey::MascotState::happy, false);
        savePng ("ui_happy.png");

        // 4) Donate QR overlay
        editor->setPreviewState (illukey::MascotState::idle, true, false);
        savePng ("ui_donate.png");

        // 5) Key Shift Tab
        editor->setPreviewState (illukey::MascotState::idle, false, true, false);
        savePng ("ui_keyshift.png");

        // 6) Feedback / Support Overlay
        editor->setPreviewState (illukey::MascotState::idle, false, false, true);
        savePng ("ui_feedback.png");
        return 0;
    }

    if (mode == "engine-test")
    {
        illukey::EngineRunner runner;
        auto loc = illukey::EngineRunner::locate();
        std::cout << "Engine locate: ok=" << (loc.ok() ? "1" : "0")
                  << " exe=" << loc.exe.getFullPathName()
                  << " problem=" << loc.problem << "\n";
        if (! loc.ok())
            return 1;

        juce::StringArray args;
        for (int i = 2; i < argc; ++i)
            args.add (argv[i]);
        if (args.isEmpty())
            args.add ("version");

        juce::String err;
        bool ok = runner.run (args, [] (const juce::var& ev) {
            std::cout << "EVENT: " << juce::JSON::toString (ev, true) << "\n";
        }, err);
        std::cout << "DONE ok=" << (ok ? "1" : "0") << " err=" << err << "\n";
        return ok ? 0 : 1;
    }

    if (mode == "update-test")
    {
        auto bustUrl = juce::String (illukey::kUpdateManifestUrl)
                       + "?t=" + juce::String (juce::Time::currentTimeMillis() / 1000);
        auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                        .withConnectionTimeoutMs (5000)
                        .withNumRedirectsToFollow (3);
        if (auto stream = juce::URL (bustUrl).createInputStream (opts))
        {
            auto text = stream->readEntireStreamAsString();
            std::cout << "RAW:\n" << text << "\n";
            auto json = juce::JSON::parse (text);
            std::cout << "version=" << json.getProperty ("version", "").toString()
                      << " notice=" << json.getProperty ("notice", "").toString()
                      << " url=" << json.getProperty ("url", "").toString() << "\n";
            return 0;
        }
        std::cout << "FAILED to fetch " << bustUrl << "\n";
        return 1;
    }

    std::cout << "Usage: illukey_devtool snapshot [dir] | engine-test [args...] | update-test\n";
    return 2;
}
