/***************************************************************************
**                                                                        **
**  Polyphone / a11y soundfont                                            **
**  Copyright (C) 2013-2026 Davy Triponney / a11y soundfont contributors  **
**                                                                        **
**  This program is free software: you can redistribute it and/or modify  **
**  it under the terms of the GNU General Public License as published by  **
**  the Free Software Foundation, either version 3 of the License, or     **
**  (at your option) any later version.                                   **
**                                                                        **
**  This program is distributed in the hope that it will be useful,       **
**  but WITHOUT ANY WARRANTY; without even the implied warranty of        **
**  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the          **
**  GNU General Public License for more details.                          **
**                                                                        **
**  You should have received a copy of the GNU General Public License     **
**  along with this program. If not, see http://www.gnu.org/licenses/.    **
**                                                                        **
***************************************************************************/

#include "audiodevicewatcher.h"

#ifdef _WIN32
#include <objbase.h>
#include <mmdeviceapi.h>

class NotificationClient : public IMMNotificationClient
{
public:
    explicit NotificationClient(std::shared_ptr<AudioDeviceWatcher::SharedState> state) :
        _referenceCount(1),
        _state(std::move(state))
    {
    }

    virtual ~NotificationClient() = default;

    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return InterlockedIncrement(&_referenceCount);
    }

    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG count = InterlockedDecrement(&_referenceCount);
        if (count == 0)
            delete this;
        return count;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, VOID ** ppvInterface) override
    {
        if (ppvInterface == nullptr)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == __uuidof(IMMNotificationClient))
        {
            *ppvInterface = static_cast<IMMNotificationClient *>(this);
            AddRef();
            return S_OK;
        }
        *ppvInterface = nullptr;
        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override
    {
        invokeCallback();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override
    {
        invokeCallback();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override
    {
        invokeCallback();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) override
    {
        invokeCallback();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override
    {
        return S_OK;
    }

    void detach()
    {
        std::shared_ptr<AudioDeviceWatcher::SharedState> st = _state;
        if (st)
        {
            std::lock_guard<std::mutex> lock(st->mutex);
            st->alive.store(false, std::memory_order_release);
            st->callback = nullptr;
        }
    }

private:
    void invokeCallback()
    {
        std::shared_ptr<AudioDeviceWatcher::SharedState> st = _state;
        if (!st || !st->alive.load(std::memory_order_acquire))
            return;
        std::function<void()> cb;
        {
            std::lock_guard<std::mutex> lock(st->mutex);
            if (!st->alive.load(std::memory_order_acquire))
                return;
            cb = st->callback;
        }
        if (cb)
            cb();
    }

    LONG _referenceCount;
    std::shared_ptr<AudioDeviceWatcher::SharedState> _state;
};
#endif

AudioDeviceWatcher::AudioDeviceWatcher(std::function<void()> onDevicesChanged) :
    _state(std::make_shared<SharedState>())
#ifdef _WIN32
    , _client(nullptr)
    , _enumerator(nullptr)
    , _coInitialized(false)
#endif
{
    _state->callback = std::move(onDevicesChanged);
#ifdef _WIN32
    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    _coInitialized = (hrInit == S_OK || hrInit == S_FALSE);

    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator), reinterpret_cast<void **>(&_enumerator))))
    {
        _enumerator = nullptr;
        return;
    }

    _client = new NotificationClient(_state);
    if (FAILED(_enumerator->RegisterEndpointNotificationCallback(_client)))
    {
        _client->Release();
        _client = nullptr;
    }
#endif
}

AudioDeviceWatcher::~AudioDeviceWatcher()
{
    {
        std::lock_guard<std::mutex> lock(_state->mutex);
        _state->alive.store(false, std::memory_order_release);
        _state->callback = nullptr;
    }
#ifdef _WIN32
    if (_client != nullptr)
    {
        _client->detach();
        if (_enumerator != nullptr)
            _enumerator->UnregisterEndpointNotificationCallback(_client);
        _client->Release();
        _client = nullptr;
    }
    if (_enumerator != nullptr)
    {
        _enumerator->Release();
        _enumerator = nullptr;
    }
    if (_coInitialized)
        CoUninitialize();
#endif
}

void AudioDeviceWatcher::setCallback(std::function<void()> onDevicesChanged)
{
    std::lock_guard<std::mutex> lock(_state->mutex);
    _state->callback = std::move(onDevicesChanged);
}

void AudioDeviceWatcher::notify()
{
    std::function<void()> cb;
    {
        std::lock_guard<std::mutex> lock(_state->mutex);
        if (!_state->alive.load(std::memory_order_acquire))
            return;
        cb = _state->callback;
    }
    if (cb)
        cb();
}
