#pragma once
#include <string>

// API keys, kept in Windows Credential Manager under "AIDaw/<account>".
namespace credentials
{
    bool save (const std::string& account, const std::string& secret);   // empty secret deletes
    std::string load (const std::string& account);
}
