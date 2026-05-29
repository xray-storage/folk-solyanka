#include "stdafx.h"
#include "hwid_collect.h"

#define _WIN32_DCOM
#include <comdef.h>
#include <Wbemidl.h>
#pragma comment(lib, "wbemuuid.lib")

static bool IsGenericHWValue(const std::string& s)
{
    if (s.empty()) return true;

    static const char* known_generic[] = {
        "None", "Default string", "To be filled by O.E.M.",
        "Not Applicable", "N/A", "Unknown", "OEM",
        "00000000", "FFFFFFFFFFFFFFFF",
        "FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF",
        nullptr
    };
    for (int i = 0; known_generic[i]; ++i)
        if (_stricmp(s.c_str(), known_generic[i]) == 0)
            return true;

    if (s.size() >= 8 && s.find_first_not_of(s[0]) == std::string::npos)
        return true;

    return false;
}

static std::string BSTRtoUTF8(BSTR bstr)
{
    if (!bstr) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, bstr, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return "";
    std::string result(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, bstr, -1, &result[0], len, nullptr, nullptr);

    while (!result.empty() && (unsigned char)result.back() <= ' ')
        result.pop_back();
    return result;
}

static std::string QueryWMIProperty(IWbemServices* pSvc, const wchar_t* wql, const wchar_t* prop)
{
    if (!pSvc) return "";

    IEnumWbemClassObject* pEnum = nullptr;
    if (FAILED(pSvc->ExecQuery(
            _bstr_t(L"WQL"), _bstr_t(wql),
            WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
            nullptr, &pEnum)) || !pEnum)
        return "";

    std::string result;
    IWbemClassObject* pObj = nullptr;
    ULONG ret = 0;
    if (pEnum->Next(WBEM_INFINITE, 1, &pObj, &ret) == WBEM_S_NO_ERROR && ret > 0)
    {
        VARIANT v;
        VariantInit(&v);
        if (SUCCEEDED(pObj->Get(prop, 0, &v, nullptr, nullptr)) && v.vt == VT_BSTR)
            result = BSTRtoUTF8(v.bstrVal);
        VariantClear(&v);
        pObj->Release();
    }
    pEnum->Release();
    return result;
}

std::string CollectHWIDString()
{
    static std::string s_cached;
    static bool        s_done = false;
    if (s_done) return s_cached;
    s_done = true;

    HRESULT hrInit = CoInitializeEx(0, COINIT_MULTITHREADED);

    bool mustUninit = (hrInit == S_OK);

    IWbemLocator*  pLoc = nullptr;
    IWbemServices* pSvc = nullptr;

    do
    {
        if (FAILED(CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER,
                                    IID_IWbemLocator, (LPVOID*)&pLoc)))
            break;

        if (FAILED(pLoc->ConnectServer(_bstr_t(L"ROOT\\CIMV2"),
                                       nullptr, nullptr, nullptr,
                                       0, nullptr, nullptr, &pSvc)))
            break;

        CoSetProxyBlanket(pSvc,
            RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
            RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE,
            nullptr, EOAC_NONE);

        std::string uuid  = QueryWMIProperty(pSvc,
            L"SELECT UUID FROM Win32_ComputerSystemProduct", L"UUID");
        std::string cpuid = QueryWMIProperty(pSvc,
            L"SELECT ProcessorId FROM Win32_Processor", L"ProcessorId");
        std::string mbser = QueryWMIProperty(pSvc,
            L"SELECT SerialNumber FROM Win32_BaseBoard", L"SerialNumber");

        s_cached  = (IsGenericHWValue(uuid)  ? "" : uuid)  + "|";
        s_cached += (IsGenericHWValue(cpuid) ? "" : cpuid) + "|";
        s_cached += (IsGenericHWValue(mbser) ? "" : mbser);

    } while (false);

    if (pSvc) pSvc->Release();
    if (pLoc) pLoc->Release();
    if (mustUninit) CoUninitialize();

    return s_cached;
}
