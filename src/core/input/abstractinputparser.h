/***************************************************************************
**                                                                        **
**  Polyphone, a soundfont editor                                         **
**  Copyright (C) 2013-2024 Davy Triponney                                **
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
****************************************************************************
**           Author: Davy Triponney                                       **
**  Website/Contact: https://www.polyphone.io                             **
**             Date: 01.01.2013                                           **
***************************************************************************/

#ifndef ABSTRACTINPUTPARSER_H
#define ABSTRACTINPUTPARSER_H

#include <functional>
#include <string>
#include <thread>

class SoundfontManager;

class AbstractInputParser
{
public:
    AbstractInputParser();
    virtual ~AbstractInputParser();

    /// Initialize the parser (done by the InputFactory)
    void initialize(const std::string &fileName, SoundfontManager * sm);

    /// Load the soundfont without tab (soundfont explorer): it is marked as temporary in the SoundfontManager
    void setTemporary(bool isTemporary) { _isTemporary = isTemporary; }

    /// Optional callback invoked when process completes (both sync and async)
    void setFinishedCallback(std::function<void()> callback) { _onFinished = std::move(callback); }

    /// Process a file.
    /// When async is false, the function returns when the job is done
    /// Otherwise the function runs on a worker thread and invokes the finished callback when done
    void process(bool async);

    /// Return true after having processed the file if it was successful
    bool isSuccess() const { return _isSuccess; }

    /// Return a reason when the process couldn't be done (isSuccess being false)
    const std::string &getError() const { return _error; }

    /// Index of the soundfont that has been created
    int getSf2Index() const { return _sf2Index; }

    /// Name of the file to open
    const std::string &getFileName() const { return _fileName; }

    /// Return true if the parser is able to quickly load details without loading all samples
    virtual bool canFastLoad() { return false; }

protected:
    virtual void processInternal(const std::string &fileName, SoundfontManager * sm, bool &success, std::string &error, int &sf2Index, std::string &tempFilePath) = 0;

private:
    void processAsync();

    std::thread _worker;
    std::function<void()> _onFinished;
    SoundfontManager * _sm;
    std::string _fileName;
    bool _isSuccess;
    std::string _error;
    int _sf2Index;
    bool _isTemporary;
};

#endif // ABSTRACTINPUTPARSER_H
