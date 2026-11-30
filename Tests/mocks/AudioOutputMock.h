/*
* If not stated otherwise in this file or this component's LICENSE file the
* following copyright and licenses apply:
*
* Copyright 2026 RDK Management
*
* Licensed under the Apache License, Version 2.0 (the "License");
* you may not use this file except in compliance with the License.
* You may obtain a copy of the License at
*
* http://www.apache.org/licenses/LICENSE-2.0
*
* Unless required by applicable law or agreed to in writing, software
* distributed under the License is distributed on an "AS IS" BASIS,
* WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
* See the License for the specific language governing permissions and
* limitations under the License.
*/

#pragma once

#include <gmock/gmock.h>
#include <interfaces/IAudioOutput.h>

class AudioOutputMock : public WPEFramework::Exchange::IAudioOutput {
public:
    AudioOutputMock() = default;
    ~AudioOutputMock() override = default;

    MOCK_METHOD(uint32_t, Register, (WPEFramework::Exchange::IAudioOutput::INotification* notification), (override));
    MOCK_METHOD(uint32_t, Unregister, (const WPEFramework::Exchange::IAudioOutput::INotification* notification), (override));
    MOCK_METHOD(uint32_t, DolbyAtmosExperience, (bool& enabled), (const, override));
    MOCK_METHOD(uint32_t, SetVolumeLevel, (const string& audioPort, const uint32_t& volumeLevel, bool& success), (override));
    MOCK_METHOD(uint32_t, SetMuted, (const string& audioPort, const bool muted, bool& success), (override));
    MOCK_METHOD(uint32_t, GetVolumeLevel, (const string& audioPort, string& affectedAudioPort, int& volumeLevel, bool& success), (override));
    MOCK_METHOD(uint32_t, GetMuted, (const string& audioPort, string& affectedAudioPort, bool& muted, bool& success), (override));
    MOCK_METHOD(uint32_t, AddRef, (), (const, override));
    MOCK_METHOD(uint32_t, Release, (), (const, override));
    MOCK_METHOD(void*, QueryInterface, (const uint32_t interfaceId), (override));
};
