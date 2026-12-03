/***************************************************************************
**  a11y_soundfont - Pure C++17 batch tool parameter definitions          **
**  Adapted from Polyphone (GPL-3.0) for headless and accessible UI use   **
***************************************************************************/

#ifndef TOOLPARAMETER_H
#define TOOLPARAMETER_H

#include <map>
#include <string>
#include <vector>

enum class ToolParamType
{
    Bool,
    Int,
    Double,
    Choice
};

struct ToolParamDef
{
    std::string key;
    std::string label;        // English label used by wxWidgets UI and NVDA
    std::string description;  // Accessible description / unit hint
    ToolParamType type = ToolParamType::Double;
    double defaultVal = 0.0;
    double minVal = 0.0;
    double maxVal = 100.0;
    double stepVal = 1.0;
    int decimals = 2;
    bool defaultBool = false;
    std::vector<std::string> choices;
};

class ToolParamValues
{
public:
    void setBool(const std::string &key, bool value) { _bools[key] = value; }
    void setInt(const std::string &key, int value) { _numbers[key] = static_cast<double>(value); }
    void setDouble(const std::string &key, double value) { _numbers[key] = value; }
    void setChoice(const std::string &key, int index) { _numbers[key] = static_cast<double>(index); }

    bool getBool(const std::string &key, bool fallback = false) const
    {
        auto it = _bools.find(key);
        return (it != _bools.end()) ? it->second : fallback;
    }

    int getInt(const std::string &key, int fallback = 0) const
    {
        auto it = _numbers.find(key);
        return (it != _numbers.end()) ? static_cast<int>(it->second) : fallback;
    }

    double getDouble(const std::string &key, double fallback = 0.0) const
    {
        auto it = _numbers.find(key);
        return (it != _numbers.end()) ? it->second : fallback;
    }

    int getChoice(const std::string &key, int fallback = 0) const
    {
        return getInt(key, fallback);
    }

    static ToolParamValues defaultsFrom(const std::vector<ToolParamDef> &defs)
    {
        ToolParamValues values;
        for (const auto &def : defs)
        {
            if (def.type == ToolParamType::Bool)
                values.setBool(def.key, def.defaultBool);
            else
                values.setDouble(def.key, def.defaultVal);
        }
        return values;
    }

private:
    std::map<std::string, double> _numbers;
    std::map<std::string, bool> _bools;
};

#endif // TOOLPARAMETER_H
