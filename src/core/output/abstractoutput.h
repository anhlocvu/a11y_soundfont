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

#ifndef ABSTRACTOUTPUT_H
#define ABSTRACTOUTPUT_H

#include <functional>
#include <map>
#include <string>
#include <thread>

class SoundfontManager;

struct OutputOption
{
    bool boolVal = false;
    int intVal = 0;
    double doubleVal = 0.0;
    std::string strVal;

    OutputOption() = default;
    OutputOption(bool b) : boolVal(b), intVal(b ? 1 : 0), doubleVal(b ? 1.0 : 0.0) {}
    OutputOption(int i) : boolVal(i != 0), intVal(i), doubleVal(static_cast<double>(i)) {}
    OutputOption(double d) : boolVal(d != 0.0), intVal(static_cast<int>(d)), doubleVal(d) {}
    OutputOption(const std::string &s) : boolVal(!s.empty() && s != "0" && s != "false"), strVal(s) {}

    bool toBool() const { return boolVal; }
    int toInt() const { return intVal; }
    double toDouble() const { return doubleVal; }
    const std::string &toString() const { return strVal; }
};

class AbstractOutput
{
public:
    AbstractOutput();
    virtual ~AbstractOutput();

    /// Initialize the exporter (done by the OutputFactory)
    void initialize(const std::string &fileName, SoundfontManager * sm);

    /// Set an option, specific to an exporter
    void setOption(const std::string &optionName, const OutputOption &value);

    /// Optional callback invoked when process completes
    void setFinishedCallback(std::function<void()> callback) { _onFinished = std::move(callback); }

    /// Process a file.
    /// If async is true, runs on a background worker thread and invokes the finished callback
    /// If async is false, the function returns when the job is done
    void process(int sf2Index, bool async);

    /// Return true after having processed the file if it was successful
    bool isSuccess() const { return _isSuccess; }

    /// Return a reason when the process couldn't be done (isSuccess being false)
    const std::string &getError() const { return _error; }

protected:
    virtual void processInternal(const std::string &fileName, SoundfontManager * sm, bool &success, std::string &error, int sf2Index, std::map<std::string, OutputOption> & options) = 0;

private:
    void processAsync();

    std::thread _worker;
    std::function<void()> _onFinished;
    SoundfontManager * _sm;
    std::string _fileName;
    bool _isSuccess;
    std::string _error;
    int _sf2Index;
    std::map<std::string, OutputOption> _options;
};

#endif // ABSTRACTOUTPUT_H
