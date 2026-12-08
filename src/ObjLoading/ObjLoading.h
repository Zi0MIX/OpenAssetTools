#pragma once

class ObjLoading
{
public:
    static class Configuration_t
    {
    public:
        bool MenuPermissiveParsing = false;
        bool MenuNoOptimization = false;
        bool LocalizePrefixKeys = false;
        bool LocalizeUseLastValue = false;
    } Configuration;
};
