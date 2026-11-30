// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 顯示屬性(組字串的底線樣式)
#pragma once
#include "Globals.h"

HRESULT CreateEnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum);
HRESULT CreateDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** ppInfo);
