#pragma once
#include "../AI/AIOrchestrator.h"
#include "../AI/CredentialStore.h"
#include "../AI/GeminiProvider.h"
#include "../Theme/FLStudioLookAndFeel.h"

// Modal content: paste, save and test an API key.
class KeySettings final : public juce::Component
{
public:
    explicit KeySettings (std::shared_ptr<IAIProvider> p) : provider (std::move (p))
    {
        for (auto* c : std::initializer_list<juce::Component*> { &title, &key, &save, &test, &remove, &status })
            addAndMakeVisible (c);

        title.setText (provider->name() + " API key (stored in Windows Credential Manager)", juce::dontSendNotification);
        key.setPasswordCharacter ('*');
        key.setText (credentials::load (provider->name().toStdString()), false);

        save.onClick = [this] { store (key.getText().trim(), "Saved."); };
        remove.onClick = [this] { key.clear(); store ({}, "Key removed."); };
        test.onClick = [this]
        {
            status.setText ("Testing...", juce::dontSendNotification);
            juce::Thread::launch ([p = provider, k = key.getText().trim(), safe = juce::Component::SafePointer<KeySettings> (this)]
            {
                juce::String error;
                p->listModels (k, error);
                juce::MessageManager::callAsync ([safe, error]
                {
                    if (safe != nullptr)
                        safe->status.setText (error.isEmpty() ? "The key works." : error, juce::dontSendNotification);
                });
            });
        };

        setSize (460, 170);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12);
        title.setBounds (area.removeFromTop (24));
        key.setBounds (area.removeFromTop (30));
        area.removeFromTop (8);
        auto buttons = area.removeFromTop (30);
        for (auto* b : { &save, &test, &remove })
            b->setBounds (buttons.removeFromLeft (100).reduced (2));
        status.setBounds (area);
    }

private:
    void store (const juce::String& value, const juce::String& done)
    {
        const bool ok = credentials::save (provider->name().toStdString(), value.toStdString());
        status.setText (ok ? done : "Could not write to Credential Manager.", juce::dontSendNotification);
    }

    std::shared_ptr<IAIProvider> provider;
    juce::Label title, status;
    juce::TextEditor key;
    juce::TextButton save { "Save" }, test { "Test key" }, remove { "Remove" };
};

// Chat history drawn as bubbles.
class Bubbles final : public juce::Component
{
public:
    void add (const ChatTurn& turn) { turns.add (turn); layout (getWidth()); }
    void clear() { turns.clear(); layout (getWidth()); }

    void layout (int width)
    {
        int y = 8;
        layouts.clear();

        for (const auto& turn : turns)
        {
            juce::AttributedString s;
            s.append (turn.text, juce::Font (juce::FontOptions (14.0f)), turn.fromUser ? theme::border : theme::text);
            auto* l = layouts.add (new juce::TextLayout());
            l->createLayout (s, (float) juce::jmax (40, width - 48));
            y += (int) l->getHeight() + 24;
        }

        setSize (width, y);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        float y = 8.0f;

        for (int i = 0; i < layouts.size(); ++i)
        {
            const bool user = turns.getReference (i).fromUser;
            const float h = layouts[i]->getHeight() + 16.0f, x = user ? 28.0f : 6.0f;
            const juce::Rectangle<float> box (x, y, (float) getWidth() - 36.0f, h);
            g.setColour (user ? theme::orange : theme::header);
            g.fillRoundedRectangle (box, 8.0f);
            layouts[i]->draw (g, box.reduced (8.0f));
            y += h + 8.0f;
        }
    }

private:
    juce::Array<ChatTurn> turns;
    juce::OwnedArray<juce::TextLayout> layouts;
};

class ChatSidebar final : public juce::Component
{
public:
    std::function<void()> onProjectChanged;

    explicit ChatSidebar (DawSession& s) : session (s)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &providerBox, &settings, &modelBox, &refresh, &view, &input, &sendButton })
            addAndMakeVisible (c);

        providerBox.addItemList ({ "Gemini", "Claude (soon)", "OpenAI (soon)", "Ollama (soon)" }, 1);
        providerBox.setSelectedId (1);
        for (int id = 2; id <= 4; ++id)
            providerBox.setItemEnabled (id, false);

        setModels (provider->defaultModels());
        settings.onClick = [this] { openSettings(); };
        refresh.onClick = [this] { refreshModels(); };
        sendButton.onClick = [this] { send (input.getText()); };
        input.onReturnKey = [this] { send (input.getText()); };
        input.setTextToShowWhenEmpty ("Ask your co-producer...", juce::Colours::grey);

        for (const char* prompt : { "Make Trap Beat", "Chords in A minor", "Balance the mix" })
        {
            auto* chip = chips.add (new juce::TextButton (prompt));
            chip->onClick = [this, chip] { send (chip->getButtonText()); };
            addAndMakeVisible (chip);
        }

        view.setViewedComponent (&bubbles, false);
        view.setScrollBarsShown (true, false);
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::panel); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (6);
        auto row = area.removeFromTop (30);
        settings.setBounds (row.removeFromRight (70).reduced (2));
        providerBox.setBounds (row.reduced (2));
        row = area.removeFromTop (30);
        refresh.setBounds (row.removeFromRight (70).reduced (2));
        modelBox.setBounds (row.reduced (2));
        row = area.removeFromTop (30);
        const int width = row.getWidth() / chips.size();
        for (auto* chip : chips)
            chip->setBounds (row.removeFromLeft (width).reduced (2));

        row = area.removeFromBottom (34);
        sendButton.setBounds (row.removeFromRight (60).reduced (2));
        input.setBounds (row.reduced (2));
        view.setBounds (area);
        bubbles.layout (area.getWidth() - view.getScrollBarThickness());
    }

private:
    void say (const juce::String& text, bool fromUser = false)
    {
        bubbles.add ({ fromUser, text });
        view.setViewPositionProportionately (0.0, 1.0);
    }

    void setModels (const juce::StringArray& models)
    {
        const auto previous = modelId();
        modelIds = models;
        modelBox.clear (juce::dontSendNotification);

        for (int i = 0; i < models.size(); ++i)
        {
            const bool paid = models[i] == "gemini-4-neon" || models[i] == "gemini-4-carbon";
            modelBox.addItem (models[i] + (paid ? "  (paid)" : ""), i + 1);
        }

        const int keep = juce::jmax (0, models.indexOf (previous.isEmpty() ? juce::String ("gemini-3.8-flash") : previous));
        modelBox.setSelectedId (keep + 1, juce::dontSendNotification);
    }

    juce::String modelId() const { return modelIds[modelBox.getSelectedId() - 1]; }

    void openSettings()
    {
        juce::DialogWindow::LaunchOptions options;
        options.content.setOwned (new KeySettings (provider));
        options.dialogTitle = "AI settings";
        options.dialogBackgroundColour = theme::panel;
        options.useNativeTitleBar = true;
        options.resizable = false;
        options.launchAsync();
    }

    juce::String apiKey() const { return credentials::load (provider->name().toStdString()); }

    void refreshModels()
    {
        const auto key = apiKey();
        if (key.isEmpty()) { say ("Add your API key in Settings first."); return; }

        juce::Thread::launch ([p = provider, key, safe = juce::Component::SafePointer<ChatSidebar> (this)]
        {
            juce::String error;
            const auto models = p->listModels (key, error);
            juce::MessageManager::callAsync ([safe, models, error]
            {
                if (safe == nullptr)
                    return;

                if (models.isEmpty()) safe->say (error.isEmpty() ? "No models found." : error);
                else { safe->setModels (models); safe->say (juce::String (models.size()) + " models loaded."); }
            });
        });
    }

    void send (const juce::String& message)
    {
        const auto text = message.trim();
        if (text.isEmpty() || busy)
            return;

        const auto key = apiKey();
        if (key.isEmpty()) { say ("Add your API key in Settings first."); return; }

        AIRequest request;
        request.model = modelId();
        request.apiKey = key;
        request.system = juce::String (musicProducerSystemPrompt + capabilityNotes);
        request.history = history;
        request.history.add ({ true, "Project state:\n" + orchestrator::snapshot (session) + "\n\nRequest: " + text });
        request.tools = orchestrator::toolDeclarations();

        input.clear();
        say (text, true);
        setBusy (true);

        juce::Thread::launch ([p = provider, request, text, generation = session.generation,
                               safe = juce::Component::SafePointer<ChatSidebar> (this)]
        {
            const auto reply = p->send (request);
            juce::MessageManager::callAsync ([safe, reply, text, generation]
            {
                if (safe != nullptr)
                    safe->receive (reply, text, generation);
            });
        });
    }

    void receive (const AIReply& reply, const juce::String& asked, int generation)
    {
        setBusy (false);

        if (reply.error.isNotEmpty()) { say (reply.error); return; }
        if (generation != session.generation) { say ("Another project was opened, so I changed nothing."); return; }

        juce::String answer = reply.text.trim();

        if (! reply.calls.isEmpty())
        {
            const auto log = orchestrator::execute (session, reply.calls);
            answer << (answer.isEmpty() ? "" : "\n\n") << "Done (one Undo reverts it):\n- " << log.joinIntoString ("\n- ");

            if (onProjectChanged)
                onProjectChanged();
        }

        say (answer);
        history.add ({ true, asked });
        history.add ({ false, answer });

        while (history.size() > 12)
            history.removeRange (0, 2);
    }

    void setBusy (bool b)
    {
        busy = b;
        sendButton.setEnabled (! b);
        sendButton.setButtonText (b ? "..." : "Send");
    }

    DawSession& session;
    std::shared_ptr<IAIProvider> provider = std::make_shared<GeminiProvider>();
    juce::ComboBox providerBox, modelBox;
    juce::StringArray modelIds;
    juce::TextButton settings { "Settings" }, refresh { "Refresh" }, sendButton { "Send" };
    juce::OwnedArray<juce::TextButton> chips;
    juce::Viewport view;
    Bubbles bubbles;
    juce::TextEditor input;
    juce::Array<ChatTurn> history;
    bool busy = false;
};
