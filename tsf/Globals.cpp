// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
#include "Globals.h"

// {BDAD0C52-F9F1-4C13-9701-14929A936A15}
const CLSID c_clsidCangjieTextService =
    {0xbdad0c52, 0xf9f1, 0x4c13, {0x97, 0x01, 0x14, 0x92, 0x9a, 0x93, 0x6a, 0x15}};
// {A9B7C03D-9186-4453-9A23-47DE9BE71900}
const GUID c_guidProfile =
    {0xa9b7c03d, 0x9186, 0x4453, {0x9a, 0x23, 0x47, 0xde, 0x9b, 0xe7, 0x19, 0x00}};
// {B2887BE5-AC53-4E79-ACC5-17C34554A1F7}
const GUID c_guidProfileQuick =
    {0xb2887be5, 0xac53, 0x4e79, {0xac, 0xc5, 0x17, 0xc3, 0x45, 0x54, 0xa1, 0xf7}};
// {4695494E-72EE-457B-B588-092D8AD883CB}
const GUID c_guidDisplayAttrInput =
    {0x4695494e, 0x72ee, 0x457b, {0xb5, 0x88, 0x09, 0x2d, 0x8a, 0xd8, 0x83, 0xcb}};
// {05BE9401-DC04-4525-8DD5-D14463DDB21B}
const GUID c_guidDisplayAttrActive =
    {0x05be9401, 0xdc04, 0x4525, {0x8d, 0xd5, 0xd1, 0x44, 0x63, 0xdd, 0xb2, 0x1b}};
// {89528FC4-31FC-4B0E-B34A-D3B6682E2406}
const GUID c_guidPreservedKeyToggle =
    {0x89528fc4, 0x31fc, 0x4b0e, {0xb3, 0x4a, 0xd3, 0xb6, 0x68, 0x2e, 0x24, 0x06}};

HINSTANCE g_hInst = nullptr;
static volatile LONG g_dllRefs = 0;

void DllAddRef() { InterlockedIncrement(&g_dllRefs); }
void DllRelease() { InterlockedDecrement(&g_dllRefs); }
long DllRefCount() { return g_dllRefs; }

std::filesystem::path ModuleDir() {
    wchar_t path[MAX_PATH * 2] = {0};
    GetModuleFileNameW(g_hInst, path, MAX_PATH * 2);
    return std::filesystem::path(path).parent_path();
}

// {2C77A81E-41CC-4178-A3A7-5F8A987568E6} = GUID_LBI_INPUTMODE
const GUID c_guidLbiInputMode =
    {0x2c77a81e, 0x41cc, 0x4178, {0xa3, 0xa7, 0x5f, 0x8a, 0x98, 0x75, 0x68, 0xe6}};
