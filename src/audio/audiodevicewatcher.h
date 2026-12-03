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

#ifndef AUDIODEVICEWATCHER_H
#define AUDIODEVICEWATCHER_H

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

struct IMMDeviceEnumerator;
class NotificationClient;

/// Watches OS audio endpoint hot-plug / default-device changes and invokes a callback.
class AudioDeviceWatcher
{
public:
    struct SharedState
    {
        std::mutex mutex;
        std::function<void()> callback;
        std::atomic<bool> alive{true};
    };

    explicit AudioDeviceWatcher(std::function<void()> onDevicesChanged = nullptr);
    ~AudioDeviceWatcher();

    void setCallback(std::function<void()> onDevicesChanged);
    void notify();

private:
    std::shared_ptr<SharedState> _state;

#ifdef _WIN32
    NotificationClient * _client;
    IMMDeviceEnumerator * _enumerator;
    bool _coInitialized;
#endif
};

#endif // AUDIODEVICEWATCHER_H
