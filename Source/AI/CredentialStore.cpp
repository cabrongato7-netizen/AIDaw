#include "CredentialStore.h"

#ifdef _WIN32
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>
 #include <wincred.h>

namespace credentials
{
    static std::wstring target (const std::string& account)
    {
        return L"AIDaw/" + std::wstring (account.begin(), account.end());   // ASCII account names
    }

    bool save (const std::string& account, const std::string& secret)
    {
        auto name = target (account);

        if (secret.empty())
            return CredDeleteW (name.c_str(), CRED_TYPE_GENERIC, 0) || GetLastError() == ERROR_NOT_FOUND;

        CREDENTIALW c {};
        c.Type = CRED_TYPE_GENERIC;
        c.TargetName = name.data();
        c.CredentialBlobSize = static_cast<DWORD> (secret.size());
        c.CredentialBlob = reinterpret_cast<LPBYTE> (const_cast<char*> (secret.data()));
        c.Persist = CRED_PERSIST_LOCAL_MACHINE;
        return CredWriteW (&c, 0) != FALSE;
    }

    std::string load (const std::string& account)
    {
        PCREDENTIALW c = nullptr;

        if (! CredReadW (target (account).c_str(), CRED_TYPE_GENERIC, 0, &c))
            return {};

        std::string secret (reinterpret_cast<const char*> (c->CredentialBlob), c->CredentialBlobSize);
        CredFree (c);
        return secret;
    }
}
#else
 #include <map>

namespace credentials   // non-Windows test builds keep keys in memory only
{
    static std::map<std::string, std::string> memory;
    bool save (const std::string& a, const std::string& s) { memory[a] = s; return true; }
    std::string load (const std::string& a) { return memory[a]; }
}
#endif
