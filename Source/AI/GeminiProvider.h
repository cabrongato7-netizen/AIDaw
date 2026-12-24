#pragma once
#include "IAIProvider.h"

class GeminiProvider final : public IAIProvider
{
public:
    juce::String name() const override { return "Gemini"; }

    juce::StringArray defaultModels() const override
    {
        return { "gemini-3.8-flash", "gemini-4-neon", "gemini-4-carbon", "gemini-helium" };
    }

    AIReply send (const AIRequest& request) const override
    {
        juce::Array<juce::var> contents;

        for (const auto& turn : request.history)
            contents.add (object ({ { "role", turn.fromUser ? "user" : "model" }, { "parts", textParts (turn.text) } }));

        const auto body = object ({
            { "systemInstruction", object ({ { "parts", textParts (request.system) } }) },
            { "contents", contents },
            { "tools", juce::Array<juce::var> { object ({ { "functionDeclarations", request.tools } }) } } });

        AIReply reply;
        const auto url = juce::URL (base + "/" + request.model + ":generateContent")
                             .withPOSTData (juce::JSON::toString (body));
        const auto json = fetch (url, request.apiKey, reply.error);
        return reply.error.isEmpty() ? parse (json) : reply;
    }

    static AIReply parse (const juce::var& json)
    {
        AIReply reply;
        const auto candidate = json["candidates"][0];

        if (const auto* parts = candidate["content"]["parts"].getArray())
            for (const auto& part : *parts)
            {
                if (part.hasProperty ("functionCall"))
                    reply.calls.add ({ part["functionCall"]["name"].toString(), part["functionCall"]["args"] });
                else if (! (bool) part["thought"])
                    reply.text << part["text"].toString();
            }

        if (reply.text.isEmpty() && reply.calls.isEmpty())
            reply.error = "The model returned nothing (" + candidate["finishReason"].toString() + "). Try rephrasing.";

        return reply;
    }

    juce::StringArray listModels (const juce::String& apiKey, juce::String& error) const override
    {
        juce::StringArray models;
        const auto json = fetch (juce::URL (base + "?pageSize=1000"), apiKey, error);

        if (const auto* list = json["models"].getArray())
            for (const auto& m : *list)
            {
                const auto id = m["name"].toString().fromFirstOccurrenceOf ("models/", false, false);
                const auto* methods = m["supportedGenerationMethods"].getArray();

                if (id.startsWith ("gemini") && methods != nullptr && methods->contains ("generateContent")
                    && ! (id.contains ("tts") || id.contains ("image") || id.contains ("live") || id.contains ("embedding")))
                    models.add (id);
            }

        return models;
    }

private:
    static juce::var object (std::initializer_list<std::pair<const char*, juce::var>> properties)
    {
        auto* o = new juce::DynamicObject();
        for (const auto& [key, value] : properties)
            o->setProperty (key, value);
        return juce::var (o);
    }

    static juce::var textParts (const juce::String& text)
    {
        return juce::Array<juce::var> { object ({ { "text", text } }) };
    }

    // The key goes in a header, never in the URL.
    static juce::var fetch (const juce::URL& url, const juce::String& apiKey, juce::String& error)
    {
        int status = 0;
        const bool post = url.getPostData().isNotEmpty();
        auto stream = url.createInputStream (
            juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                .withExtraHeaders ("Content-Type: application/json\r\nx-goog-api-key: " + apiKey)
                .withHttpRequestCmd (post ? "POST" : "GET")
                .withConnectionTimeoutMs (180000)
                .withStatusCode (&status));

        if (stream == nullptr)
        {
            error = "Could not reach Google. Check your internet connection.";
            return {};
        }

        const auto json = juce::JSON::parse (stream->readEntireStreamAsString());

        if (status != 200)
            error = "HTTP " + juce::String (status) + ": " + json["error"]["message"].toString();

        return json;
    }

    const juce::String base { "https://generativelanguage.googleapis.com/v1beta/models" };
};
