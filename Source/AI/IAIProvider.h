#pragma once
#include <juce_core/juce_core.h>

// Everything a provider needs, in provider-neutral form. Adapters translate it to their API.
struct ChatTurn { bool fromUser; juce::String text; };
struct ToolCall { juce::String name; juce::var args; };

struct AIRequest
{
    juce::String model, apiKey, system;
    juce::Array<ChatTurn> history;   // ends with the newest user turn
    juce::var tools;                 // [{ name, description, parameters (JSON Schema) }]
};

struct AIReply
{
    juce::String text, error;
    juce::Array<ToolCall> calls;
};

// Both calls block, so run them on a background thread.
class IAIProvider
{
public:
    virtual ~IAIProvider() = default;
    virtual juce::String name() const = 0;
    virtual juce::StringArray defaultModels() const = 0;
    virtual AIReply send (const AIRequest&) const = 0;
    virtual juce::StringArray listModels (const juce::String& apiKey, juce::String& error) const = 0;
};
