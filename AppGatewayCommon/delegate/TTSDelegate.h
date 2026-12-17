/**
 * If not stated otherwise in this file or this component's LICENSE
 * file the following copyright and licenses apply:
 *
 * Copyright 2020 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 **/
#pragma once
#include "StringUtils.h"
#include "BaseEventDelegate.h"
#include <interfaces/ITextToSpeech.h>
#include "UtilsLogging.h"
#include "ContextUtils.h"
#include "UtilsFirebolt.h"
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <limits>
#include "ObjectUtils.h"
#include "UtilsFirebolt.h"


#define TTS_CALLSIGN "org.rdk.TextToSpeech"
#define APP_API_METHOD_PREFIX "TextToSpeech."
#define APP_SPEECH_SYNTHESIS_METHOD_PREFIX "SpeechSynthesis."
// Accepted ranges for SpeechSynthesis.speak numeric options.
#define TTS_VOLUME_MIN 0.0
#define TTS_VOLUME_MAX 1.0
#define TTS_RATE_MIN 0.1
#define TTS_RATE_MAX 10.0
#define TTS_PITCH_MIN 0.0
#define TTS_PITCH_MAX 2.0


using namespace WPEFramework;

class TTSDelegate : public BaseEventDelegate
{
public:
    TTSDelegate(PluginHost::IShell *shell) : BaseEventDelegate(shell), mTextToSpeech(nullptr), mShell(shell), mNotificationHandler(*this) {}

    ~TTSDelegate()
    {
        {
            std::lock_guard<std::mutex> lock(mTTSMutex);
            if (nullptr != mTextToSpeech)
            {
                if (GetRegistered())
                {
                    mTextToSpeech->Unregister(&mNotificationHandler);
                    SetRegistered(false);
                }
                mTextToSpeech->Release();
                mTextToSpeech = nullptr;
            }
        }
        
    }

    bool HandleSubscription(Exchange::IAppNotificationHandler::IEmitter *cb, const string &event, const bool listen)
    {
        if (listen)
        {
            if (Register())
            {
                AddNotification(event, cb);
                return true;
            }
            return false;
        }
        else
        {
            // Not removing the notification subscription for cases where one event is removed
            RemoveNotification(event, cb);
        }
        return true;
    }

    bool HandleEvent(Exchange::IAppNotificationHandler::IEmitter *cb, const string &event, const bool listen, bool &registrationError)
    {
        // Check if event starts with TextToSpeech or SpeechSynthesis, case insensitive.
        if (StringUtils::checkStartsWithCaseInsensitive(event, APP_API_METHOD_PREFIX) ||
            StringUtils::checkStartsWithCaseInsensitive(event, APP_SPEECH_SYNTHESIS_METHOD_PREFIX))
        {
            registrationError = !HandleSubscription(cb, event, listen);
            return true;
        }
        registrationError = true; // event not recognized - signal error to caller
        return false;
    }

    Core::hresult TextToSpeechSpeak(const Exchange::GatewayContext& ctx, const string& payload, string& result)
    {
        JsonObject paramsObj;
        string callsign = ctx.appId;
        string text;

        if (payload.empty() || "null" == payload) {
             LOGWARN("TextToSpeechSpeak: payload is required");
             ErrorUtils::CustomBadRequest("Payload is required", result);
             return Core::ERROR_BAD_REQUEST;
         }
         if (!paramsObj.FromString(payload)) {
             LOGWARN("TextToSpeechSpeak: invalid JSON payload");
             ErrorUtils::CustomBadRequest("Invalid JSON payload", result);
             return Core::ERROR_BAD_REQUEST;
         }

         if (paramsObj.FromString(payload)) {
            // Parse and validate payload
            // if callsign is available use that, otherwise use the app id
            if (paramsObj.HasLabel("callsign") && Core::JSON::Variant::type::STRING == paramsObj["callsign"].Content()) {
                callsign = paramsObj.Get("callsign").String();
            }
            if (paramsObj.HasLabel("text") && Core::JSON::Variant::type::STRING == paramsObj["text"].Content()) {
                text = paramsObj.Get("text").String();
            }
        }

        if (text.empty() || callsign.empty()) {
            return Core::ERROR_INVALID_INPUT_LENGTH;
        }
        auto tts = GetTTS();
        if (nullptr == tts) return Core::ERROR_UNAVAILABLE;
        uint32_t speechid;
        Exchange::ITextToSpeech::TTSErrorDetail status;
        auto ret = tts->Speak(callsign, text, speechid, status);
        if (Core::ERROR_NONE == ret) {
            JsonObject response;
            response["speechid"] = speechid;
            response["TTS_Status"] = static_cast<uint8_t>(status);
            response["success"] = (Exchange::ITextToSpeech::TTSErrorDetail::TTS_OK == status);
            response.ToString(result);
        } else {
            LOGERR("TextToSpeech::Speak failed for callsign %s with error %u", callsign.c_str(), ret);
            ErrorUtils::CustomInternal("Failed to speak text", result);
        }
        return ret;
    }

    // ---- SpeechSynthesis.* request handling ----
    // Called by AppGatewayCommon; reuses the same cached ITextToSpeech interface as notifications.
    Core::hresult SpeechSynthesisVoices(const std::string& payload, std::string& result)
    {
        result = "[]";

        auto* tts = GetTTS();
        if (nullptr == tts) {
            return Core::ERROR_NONE;
        }

        std::string languageFilter;
        if (!payload.empty() && (payload != "null")) {
            Core::JSON::VariantContainer params;
            if (!params.FromString(payload)) {
                return BadSpeechSynthesisRequest("SpeechSynthesis.voices requires a valid JSON object payload", result);
            }

            if (!(TryGetStringField(params, "lang", languageFilter) ||
                  TryGetStringField(params, "language", languageFilter) ||
                  TryGetStringField(params, "value", languageFilter))) {
                languageFilter.clear();
            }
        }

        Exchange::ITextToSpeech::IVoiceInfoIterator* voices = nullptr;
        const auto status = tts->GetVoices(languageFilter, voices);

        if (Core::ERROR_NONE != status) {
            return MapTtsTransportError(status, "voices", result);
        }

        if (nullptr == voices) {
            return Core::ERROR_NONE;
        }

        std::string serializedVoices = "[";
        bool firstVoice = true;
        Exchange::ITextToSpeech::VoiceInfo voice{};
        while (voices->Next(voice)) {
            if (!firstVoice) {
                serializedVoices += ",";
            }
            serializedVoices += SerializeVoiceInfo(voice);
            firstVoice = false;
        }
        voices->Release();

        serializedVoices += "]";
        result = std::move(serializedVoices);
        return Core::ERROR_NONE;
    }

    Core::hresult SpeechSynthesisSpeak(const std::string& appId, const std::string& payload, std::string& result)
    {
        Core::JSON::VariantContainer params;
        if (!params.FromString(payload)) {
            return BadSpeechSynthesisRequest("SpeechSynthesis.speak requires a valid JSON object payload", result);
        }

        std::string text;
        if (!TryGetStringField(params, "text", text) || text.empty()) {
            return BadSpeechSynthesisRequest("SpeechSynthesis.speak requires a non-empty 'text' field", result);
        }

        auto* tts = GetTTS();
        if (nullptr == tts) {
            ErrorUtils::NotAvailable(result);
            return Core::ERROR_UNAVAILABLE;
        }

        Exchange::ITextToSpeech::TTSErrorDetail detailStatus = Exchange::ITextToSpeech::TTS_OK;
        uint32_t utteranceId = 0;

        Exchange::ITextToSpeech::SpeechUtterance utterance{};
        utterance.language = "";
        utterance.voice = "";
        utterance.volume = -1.0;
        utterance.rate = -1.0;
        utterance.pitch = -1.0;

        // Stays empty when 'options' is absent, so the checks below simply find no fields.
        Core::JSON::VariantContainer options;
        TryGetObjectField(params, "options", options);
        const char* invalidField = ApplyUtteranceOverrides(params, options, utterance);
        // Validate every numeric field before touching the TTS interface.
        if (invalidField != nullptr && *invalidField != '\0') {
            return BadSpeechSynthesisRequest(std::string("SpeechSynthesis.speak has an invalid '") + invalidField + "' value", result);
        }

        const auto status = tts->SpeakWithUtterance(appId, utterance, text, utteranceId, detailStatus);

        // Implementation collapses every TTS-level failure to ERROR_GENERAL, so detailStatus (when set) takes precedence.
        if ((Core::ERROR_NONE != status) && (Exchange::ITextToSpeech::TTS_OK == detailStatus)) {
            return MapTtsTransportError(status, "speak", result);
        }

        const auto detailResult = MapTtsDetailError(detailStatus, "speak", result);
        if (Core::ERROR_NONE != detailResult) {
            return detailResult;
        }

        result = std::to_string(utteranceId);
        return Core::ERROR_NONE;
    }

    Core::hresult SpeechSynthesisCancel(const std::string& payload, std::string& result)
    {
        Core::JSON::VariantContainer params;
        if (!params.FromString(payload)) {
            return BadSpeechSynthesisRequest("SpeechSynthesis.cancel requires a valid JSON object payload", result);
        }

        uint32_t utteranceId = 0;
        if (!(TryGetUInt32Field(params, "utteranceId", utteranceId) ||
              TryGetUInt32Field(params, "speechId", utteranceId) ||
              TryGetUInt32Field(params, "value", utteranceId))) {
            return BadSpeechSynthesisRequest("SpeechSynthesis.cancel requires a numeric 'utteranceId' field", result);
        }

        auto* tts = GetTTS();
        if (nullptr == tts) {
            ErrorUtils::NotAvailable(result);
            return Core::ERROR_UNAVAILABLE;
        }

        const auto status = tts->Cancel(utteranceId);
        if (Core::ERROR_NONE != status) {
            return MapTtsTransportError(status, "cancel", result);
        }

        result = "null";
        return Core::ERROR_NONE;
    }

    Core::hresult SpeechSynthesisPause(const std::string& payload, std::string& result)
    {
        Core::JSON::VariantContainer params;
        if (!params.FromString(payload)) {
            return BadSpeechSynthesisRequest("SpeechSynthesis.pause requires a valid JSON object payload", result);
        }

        uint32_t utteranceId = 0;
        if (!(TryGetUInt32Field(params, "utteranceId", utteranceId) ||
              TryGetUInt32Field(params, "speechId", utteranceId) ||
              TryGetUInt32Field(params, "value", utteranceId))) {
            return BadSpeechSynthesisRequest("SpeechSynthesis.pause requires a numeric 'utteranceId' field", result);
        }

        auto* tts = GetTTS();
        if (nullptr == tts) {
            ErrorUtils::NotAvailable(result);
            return Core::ERROR_UNAVAILABLE;
        }

        Exchange::ITextToSpeech::TTSErrorDetail detailStatus = Exchange::ITextToSpeech::TTS_OK;
        const auto status = tts->Pause(utteranceId, detailStatus);

        // Implementation collapses every TTS-level failure to ERROR_GENERAL, so detailStatus (when set) takes precedence.
        if ((Core::ERROR_NONE != status) && (Exchange::ITextToSpeech::TTS_OK == detailStatus)) {
            return MapTtsTransportError(status, "pause", result);
        }

        const auto detailResult = MapTtsDetailError(detailStatus, "pause", result);
        if (Core::ERROR_NONE != detailResult) {
            return detailResult;
        }

        result = "null";
        return Core::ERROR_NONE;
    }

    Core::hresult SpeechSynthesisResume(const std::string& payload, std::string& result)
    {
        Core::JSON::VariantContainer params;
        if (!params.FromString(payload)) {
            return BadSpeechSynthesisRequest("SpeechSynthesis.resume requires a valid JSON object payload", result);
        }

        uint32_t utteranceId = 0;
        if (!(TryGetUInt32Field(params, "utteranceId", utteranceId) ||
              TryGetUInt32Field(params, "speechId", utteranceId) ||
              TryGetUInt32Field(params, "value", utteranceId))) {
            return BadSpeechSynthesisRequest("SpeechSynthesis.resume requires a numeric 'utteranceId' field", result);
        }

        auto* tts = GetTTS();
        if (nullptr == tts) {
            ErrorUtils::NotAvailable(result);
            return Core::ERROR_UNAVAILABLE;
        }

        Exchange::ITextToSpeech::TTSErrorDetail detailStatus = Exchange::ITextToSpeech::TTS_OK;
        const auto status = tts->Resume(utteranceId, detailStatus);

        // Implementation collapses every TTS-level failure to ERROR_GENERAL, so detailStatus (when set) takes precedence.
        if ((Core::ERROR_NONE != status) && (Exchange::ITextToSpeech::TTS_OK == detailStatus)) {
            return MapTtsTransportError(status, "resume", result);
        }

        const auto detailResult = MapTtsDetailError(detailStatus, "resume", result);
        if (Core::ERROR_NONE != detailResult) {
            return detailResult;
        }

        result = "null";
        return Core::ERROR_NONE;
    }

private:

    // ---- SpeechSynthesis helpers ----
    static bool TryGetStringField(const Core::JSON::VariantContainer& container, const char* fieldName, std::string& value)
    {
        if (!container.HasLabel(fieldName)) {
            return false;
        }
        const auto& field = container.Get(fieldName);
        if (field.Content() != Core::JSON::Variant::type::STRING) {
            return false;
        }
        value = field.String();
        return true;
    }

    enum class NumericFieldStatus { Absent, Valid, Invalid };

    // Single pass per field: absent, or type-checked, fully parsed and range-checked into value.
    static NumericFieldStatus TryGetNumericField(const Core::JSON::VariantContainer& container, const char* fieldName,
                                                 double minValue, double maxValue, double& value)
    {
        if (!container.HasLabel(fieldName)) {
            return NumericFieldStatus::Absent;
        }
        const auto& field = container.Get(fieldName);
        const auto type = field.Content();
        if ((type != Core::JSON::Variant::type::NUMBER) && (type != Core::JSON::Variant::type::FLOAT) &&
            (type != Core::JSON::Variant::type::DOUBLE)) {
            return NumericFieldStatus::Invalid;
        }
        // Raw token text: Variant::Float()/Double() return 0 for decimals in this build.
        const std::string text = field.String();
        char* end = nullptr;
        errno = 0;
        const double parsed = std::strtod(text.c_str(), &end);
        // Negated comparison also rejects NaN.
        if ((end == text.c_str()) || (*end != '\0') || (errno != 0) || !(parsed >= minValue && parsed <= maxValue)) {
            return NumericFieldStatus::Invalid;
        }
        value = parsed;
        return NumericFieldStatus::Valid;
    }

    static bool TryGetUInt32Field(const Core::JSON::VariantContainer& container, const char* fieldName, uint32_t& value)
    {
        if (!container.HasLabel(fieldName)) {
            return false;
        }
        const auto& field = container.Get(fieldName);
        if (field.Content() == Core::JSON::Variant::type::NUMBER) {
            const double numericValue = field.Number();
            if (!std::isfinite(numericValue) || (numericValue < 0.0) ||
                (numericValue > static_cast<double>(std::numeric_limits<uint32_t>::max()))) {
                return false;
            }
            const uint32_t convertedValue = static_cast<uint32_t>(numericValue);
            if (numericValue != static_cast<double>(convertedValue)) {
                return false;
            }
            value = convertedValue;
            return true;
        }
        if (field.Content() == Core::JSON::Variant::type::STRING) {
            try {
                size_t processed = 0;
                const auto parsed = std::stoull(field.String(), &processed, 10);
                if ((processed != field.String().size()) || (parsed > std::numeric_limits<uint32_t>::max())) {
                    return false;
                }
                value = static_cast<uint32_t>(parsed);
                return true;
            } catch (...) {
                return false;
            }
        }
        return false;
    }

    static bool TryGetObjectField(const Core::JSON::VariantContainer& container, const char* fieldName, Core::JSON::VariantContainer& value)
    {
        if (!container.HasLabel(fieldName)) {
            return false;
        }
        const auto& field = container.Get(fieldName);
        if (field.Content() != Core::JSON::Variant::type::OBJECT) {
            return false;
        }
        value = field.Object();
        return true;
    }

    static Core::hresult BadSpeechSynthesisRequest(const std::string& message, std::string& result)
    {
        ErrorUtils::CustomBadRequest(message, result);
        return Core::ERROR_BAD_REQUEST;
    }

    static Core::hresult MapTtsTransportError(const Core::hresult status, const std::string& action, std::string& result)
    {
        if (Core::ERROR_NONE != status) {
            LOGERR("SpeechSynthesis %s transport call failed with status %u", action.c_str(), static_cast<uint32_t>(status));
        }

        switch (status) {
        case Core::ERROR_NONE:
            return Core::ERROR_NONE;
        case Core::ERROR_NOT_SUPPORTED:
            ErrorUtils::NotSupported(result);
            return Core::ERROR_NOT_SUPPORTED;
        case Core::ERROR_UNAVAILABLE:
            ErrorUtils::NotAvailable(result);
            return Core::ERROR_UNAVAILABLE;
        default:
            ErrorUtils::CustomInternal("SpeechSynthesis " + action + " failed", result);
            return Core::ERROR_GENERAL;
        }
    }

    static Core::hresult MapTtsDetailError(const Exchange::ITextToSpeech::TTSErrorDetail status, const std::string& action, std::string& result)
    {
        if (Exchange::ITextToSpeech::TTS_OK != status) {
            LOGERR("SpeechSynthesis %s failed with TTS detail status %d", action.c_str(), static_cast<int>(status));
        }

        switch (status) {
        case Exchange::ITextToSpeech::TTS_OK:
            return Core::ERROR_NONE;
        case Exchange::ITextToSpeech::TTS_NOT_ENABLED:
            ErrorUtils::NotAvailable(result);
            return Core::ERROR_UNAVAILABLE;
        case Exchange::ITextToSpeech::TTS_NO_ACCESS:
            ErrorUtils::NotPermitted(result);
            return Core::ERROR_GENERAL;
        case Exchange::ITextToSpeech::TTS_INVALID_CONFIGURATION:
            ErrorUtils::CustomBadRequest("Invalid speech synthesis configuration", result);
            return Core::ERROR_BAD_REQUEST;
        case Exchange::ITextToSpeech::TTS_FAIL:
        default:
            ErrorUtils::CustomInternal("SpeechSynthesis " + action + " failed", result);
            return Core::ERROR_GENERAL;
        }
    }

    // Returns the name of the first present numeric field that is invalid, or nullptr when all are valid.
    // Applies params, then options (options wins). Returns the name of the first invalid numeric field, or nullptr.
    static const char* ApplyUtteranceOverrides(const Core::JSON::VariantContainer& params,
                                               const Core::JSON::VariantContainer& options,
                                               Exchange::ITextToSpeech::SpeechUtterance& utterance)
    {
        std::string stringValue;
        if (TryGetStringField(params, "lang", stringValue) || TryGetStringField(params, "language", stringValue)) {
            utterance.language = stringValue;
        }
        if (TryGetStringField(options, "lang", stringValue) || TryGetStringField(options, "language", stringValue)) {
            utterance.language = stringValue;
        }
        // An empty voice means "use the default voice", so it is ignored.
        if (TryGetStringField(params, "voice", stringValue) && !stringValue.empty()) {
            utterance.voice = stringValue;
        }
        if (TryGetStringField(options, "voice", stringValue) && !stringValue.empty()) {
            utterance.voice = stringValue;
        }

        const auto applyNumeric = [&](const char* name, double minValue, double maxValue, double& target) -> const char* {
            double fromParams = 0.0;
            double fromOptions = 0.0;
            const auto paramsStatus = TryGetNumericField(params, name, minValue, maxValue, fromParams);
            const auto optionsStatus = TryGetNumericField(options, name, minValue, maxValue, fromOptions);
            if ((paramsStatus == NumericFieldStatus::Invalid) || (optionsStatus == NumericFieldStatus::Invalid)) {
                return name;
            }
            if (optionsStatus == NumericFieldStatus::Valid) {
                target = fromOptions;
            } else if (paramsStatus == NumericFieldStatus::Valid) {
                target = fromParams;
            }
            return nullptr;
        };

        if (const char* invalid = applyNumeric("volume", TTS_VOLUME_MIN, TTS_VOLUME_MAX, utterance.volume)) {
            return invalid;
        }
        if (const char* invalid = applyNumeric("rate", TTS_RATE_MIN, TTS_RATE_MAX, utterance.rate)) {
            return invalid;
        }
        if (const char* invalid = applyNumeric("pitch", TTS_PITCH_MIN, TTS_PITCH_MAX, utterance.pitch)) {
            return invalid;
        }
        return nullptr;
    }

    static std::string SerializeVoiceInfo(const Exchange::ITextToSpeech::VoiceInfo& voice)
    {
        JsonObject voiceObject;
        voiceObject["name"] = voice.name;
        voiceObject["lang"] = voice.language;
        voiceObject["default"] = voice.isDefault;

        std::string serialized;
        voiceObject.ToString(serialized);
        return serialized;
    }

    Exchange::ITextToSpeech* GetTTS() {
        std::lock_guard<std::mutex> lock(mTTSMutex);
        if ((nullptr == mTextToSpeech) && (nullptr != mShell)) {
            mTextToSpeech = mShell->QueryInterfaceByCallsign<Exchange::ITextToSpeech>(TTS_CALLSIGN);
            if (nullptr == mTextToSpeech) {
                LOGERR("Failed to get TextToSpeech COM interface");
            }
        }
        return mTextToSpeech;
    }

    class TTSNotificationHandler : public Exchange::ITextToSpeech::INotification
    {
    public:
        TTSNotificationHandler(TTSDelegate &parent) : mParent(parent) {}
        ~TTSNotificationHandler() {}

        void DispatchUtteranceEvent(const uint32_t speechid, const string& eventName)
        {
            JsonObject payload;
            payload["utteranceId"] = speechid;
            payload["event"] = eventName;

            string payloadString;
            payload.ToString(payloadString);
            mParent.Dispatch("SpeechSynthesis.onUtteranceEvent", payloadString);
        }
            
        void OnVoiceChanged(const string voice)
        {
            mParent.Dispatch("TextToSpeech.onVoiceChanged", ObjectUtils::CreateStringObject(voice));
        }
        // Legacy per-event notification is kept alongside the unified onUtteranceEvent for backward compatibility.
        void OnSpeechReady(const uint32_t speechid)
        {
            mParent.Dispatch("TextToSpeech.onWillSpeak", ObjectUtils::CreateUInt32Object(speechid));
            DispatchUtteranceEvent(speechid, "synthesisStarting");
        }
        void OnSpeechStarted(const uint32_t speechid)
        {
            mParent.Dispatch("TextToSpeech.onSpeechStart", ObjectUtils::CreateUInt32Object(speechid));
            DispatchUtteranceEvent(speechid, "playbackStarting");
        }
        void OnSpeechPaused(const uint32_t speechid)
        {
            mParent.Dispatch("TextToSpeech.onSpeechPause", ObjectUtils::CreateUInt32Object(speechid));
            DispatchUtteranceEvent(speechid, "paused");
        }
        void OnSpeechResumed(const uint32_t speechid)
        {
            mParent.Dispatch("TextToSpeech.onSpeechResume", ObjectUtils::CreateUInt32Object(speechid));
            DispatchUtteranceEvent(speechid, "resumed");
        }
        void OnSpeechInterrupted(const uint32_t speechid)
        {
            mParent.Dispatch("TextToSpeech.onSpeechInterrupted", ObjectUtils::CreateUInt32Object(speechid));
            DispatchUtteranceEvent(speechid, "interrupted");
        }
        void OnNetworkError(const uint32_t speechid)
        {
            mParent.Dispatch("TextToSpeech.onNetworkError", ObjectUtils::CreateUInt32Object(speechid));
            DispatchUtteranceEvent(speechid, "networkFailed");
        }
        void OnPlaybackError(const uint32_t speechid)
        {
            mParent.Dispatch("TextToSpeech.onPlaybackError", ObjectUtils::CreateUInt32Object(speechid));
            DispatchUtteranceEvent(speechid, "playbackFailed");
        }
        void OnSpeechComplete(const uint32_t speechid)
        {
            mParent.Dispatch("TextToSpeech.onSpeechComplete", ObjectUtils::CreateUInt32Object(speechid));
            DispatchUtteranceEvent(speechid, "completed");
        }

        void OnTTSStateChanged(const bool state) {
            mParent.Dispatch("TextToSpeech.onTtsstatechanged", ObjectUtils::CreateBooleanJsonString("value", state));
        }

        void OnVoicesChanged() override
        {
            mParent.Dispatch("SpeechSynthesis.onVoicesChanged", "null");
        }

        BEGIN_INTERFACE_MAP(TTSNotificationHandler)
        INTERFACE_ENTRY(Exchange::ITextToSpeech::INotification)
        END_INTERFACE_MAP
    private:
        TTSDelegate &mParent;
        
    };
    Exchange::ITextToSpeech *mTextToSpeech;
    PluginHost::IShell *mShell;
    Core::Sink<TTSNotificationHandler> mNotificationHandler;
    mutable std::mutex mTTSMutex;
    bool registered = false;
    mutable std::mutex registerMutex;

    // New Method for Set registered
    void SetRegistered(bool state)
    {
        std::lock_guard<std::mutex> lock(registerMutex);
        registered = state;
    }

    // New Method for get registered
    bool GetRegistered()
    {
        std::lock_guard<std::mutex> lock(registerMutex);
        return registered;
    }

    bool Register()
    {
        auto tts = GetTTS();    
        if (nullptr == tts)
        {
            LOGERR("TextToSpeech interface not available");
            return false;
        }
        std::lock_guard<std::mutex> lock(registerMutex);
        if (!registered)
        {
            if (nullptr != tts) {
                LOGINFO("Registering for TextToSpeech notifications");
                tts->Register(&mNotificationHandler);
                registered = true;
            } else {
                LOGERR("Failed to register for TextToSpeech notifications because interface is null");
                return false;
            }
        }
        return true;
    }
};
