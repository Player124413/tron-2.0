#include "Stdafx.h"
#include "RetailStrings.h"
#include "ClientResShared.h"

#include <cstring>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
	const char* const kRetailResourceFile = "CRES.DLL";
	const uint32 kResourceTypeString = 6;
	const uint32 kSubdirectoryFlag = 0x80000000;

	class CPEImage
	{
	public:
		explicit CPEImage(const std::vector<uint8>& data) : m_Data(data) {}

		bool Read16(uint32 nOffset, uint16& nValue) const
		{
			if (nOffset + 2 > m_Data.size()) return false;
			nValue = (uint16)(m_Data[nOffset] | (m_Data[nOffset + 1] << 8));
			return true;
		}

		bool Read32(uint32 nOffset, uint32& nValue) const
		{
			if (nOffset + 4 > m_Data.size()) return false;
			nValue = (uint32)m_Data[nOffset] | ((uint32)m_Data[nOffset + 1] << 8) |
				((uint32)m_Data[nOffset + 2] << 16) | ((uint32)m_Data[nOffset + 3] << 24);
			return true;
		}

		bool Init()
		{
			uint32 nPEOffset;
			uint32 nSignature;
			if (!Read32(0x3C, nPEOffset) || !Read32(nPEOffset, nSignature) || nSignature != 0x00004550)
				return false;

			uint32 nCoff = nPEOffset + 4;
			uint16 nSections, nOptionalSize, nMagic;
			if (!Read16(nCoff + 2, nSections) || !Read16(nCoff + 16, nOptionalSize))
				return false;

			uint32 nOptional = nCoff + 20;
			if (!Read16(nOptional, nMagic) || nMagic != 0x10B)
				return false;

			// Data directory 2 of a PE32 optional header is the resource table.
			if (!Read32(nOptional + 112, m_nResourceRVA))
				return false;

			uint32 nSectionTable = nOptional + nOptionalSize;
			for (uint16 i = 0; i < nSections; ++i)
			{
				uint32 nSection = nSectionTable + i * 40;
				Section s;
				if (!Read32(nSection + 8, s.nVirtualSize) || !Read32(nSection + 12, s.nVirtualAddress) ||
					!Read32(nSection + 16, s.nRawSize) || !Read32(nSection + 20, s.nRawOffset))
					return false;
				m_Sections.push_back(s);
			}

			return RVAToOffset(m_nResourceRVA, m_nResourceOffset);
		}

		bool RVAToOffset(uint32 nRVA, uint32& nOffset) const
		{
			for (const Section& s : m_Sections)
			{
				uint32 nSize = s.nVirtualSize ? s.nVirtualSize : s.nRawSize;
				if (nRVA >= s.nVirtualAddress && nRVA < s.nVirtualAddress + nSize)
				{
					nOffset = nRVA - s.nVirtualAddress + s.nRawOffset;
					return true;
				}
			}
			return false;
		}

		// Calls fn(nId, nEntryValue) for each entry of the resource directory at nDirOffset.
		template <typename Fn>
		bool ForEachEntry(uint32 nDirOffset, Fn fn) const
		{
			uint16 nNamed, nIds;
			uint32 nDir = m_nResourceOffset + nDirOffset;
			if (!Read16(nDir + 12, nNamed) || !Read16(nDir + 14, nIds))
				return false;

			for (uint32 i = 0; i < (uint32)nNamed + nIds; ++i)
			{
				uint32 nName, nValue;
				if (!Read32(nDir + 16 + i * 8, nName) || !Read32(nDir + 20 + i * 8, nValue))
					return false;
				fn(nName, nValue);
			}
			return true;
		}

		uint32 ResourceOffset() const { return m_nResourceOffset; }
		const std::vector<uint8>& Data() const { return m_Data; }

	private:
		struct Section
		{
			uint32 nVirtualSize;
			uint32 nVirtualAddress;
			uint32 nRawSize;
			uint32 nRawOffset;
		};

		const std::vector<uint8>& m_Data;
		std::vector<Section> m_Sections;
		uint32 m_nResourceRVA = 0;
		uint32 m_nResourceOffset = 0;
	};

	// Windows LoadStringA converts to code page 1252. Characters outside it become '?'.
	char ToCodePage1252(uint16 c)
	{
		if (c < 0x80 || (c >= 0xA0 && c <= 0xFF)) return (char)c;
		switch (c)
		{
			case 0x2018: return (char)0x91;
			case 0x2019: return (char)0x92;
			case 0x201C: return (char)0x93;
			case 0x201D: return (char)0x94;
			case 0x2022: return (char)0x95;
			case 0x2013: return (char)0x96;
			case 0x2014: return (char)0x97;
			case 0x2026: return (char)0x85;
			case 0x2122: return (char)0x99;
			default: return '?';
		}
	}

	char ToCodePage1251(uint16 c)
	{
		if (c < 0x80) return (char)c;
		if (c >= 0x0410 && c <= 0x042F) return (char)(0xC0 + c - 0x0410);
		if (c >= 0x0430 && c <= 0x044F) return (char)(0xE0 + c - 0x0430);
		if (c >= 0x0402 && c <= 0x040F) return (char)(0x80 + c - 0x0402);
		if (c >= 0x0452 && c <= 0x045F) return (char)(0x90 + c - 0x0452);
		switch (c)
		{
			case 0x0401: return (char)0xA8;
			case 0x0451: return (char)0xB8;
			case 0x2018: return (char)0x91;
			case 0x2019: return (char)0x92;
			case 0x201C: return (char)0x93;
			case 0x201D: return (char)0x94;
			case 0x2022: return (char)0x95;
			case 0x2013: return (char)0x96;
			case 0x2014: return (char)0x97;
			case 0x2026: return (char)0x85;
			case 0x20AC: return (char)0x88;
			default: return '?';
		}
	}

	void ReadStringBlock(const CPEImage& image, uint32 nBlockId, uint32 nDataEntry,
		std::unordered_map<int, std::string>& table, bool bCyrillic = false)
	{
		uint32 nDataRVA, nDataSize, nDataOffset;
		uint32 nEntry = image.ResourceOffset() + nDataEntry;
		if (!image.Read32(nEntry, nDataRVA) || !image.Read32(nEntry + 4, nDataSize) ||
			!image.RVAToOffset(nDataRVA, nDataOffset))
			return;

		// A block holds 16 strings: block n holds the IDs (n - 1) * 16 to (n - 1) * 16 + 15.
		uint32 nPos = nDataOffset;
		uint32 nEnd = nDataOffset + nDataSize;
		for (uint32 i = 0; i < 16 && nPos + 2 <= nEnd; ++i)
		{
			uint16 nLen;
			if (!image.Read16(nPos, nLen)) return;
			nPos += 2;
			if (nPos + nLen * 2 > nEnd) return;

			if (nLen)
			{
				std::string s;
				s.reserve(nLen);
				for (uint16 c = 0; c < nLen; ++c)
				{
					uint16 ch;
					image.Read16(nPos + c * 2, ch);
					s.push_back(bCyrillic ? ToCodePage1251(ch) : ToCodePage1252(ch));
				}
				table.emplace((int)((nBlockId - 1) * 16 + i), std::move(s));
			}
			nPos += nLen * 2;
		}
	}

	bool ParseStringTable(const std::vector<uint8>& data, std::unordered_map<int, std::string>& table, bool bCyrillic = false)
	{
		CPEImage image(data);
		if (!image.Init()) return false;

		return image.ForEachEntry(0, [&](uint32 nType, uint32 nTypeValue)
		{
			if (nType != kResourceTypeString || !(nTypeValue & kSubdirectoryFlag)) return;

			image.ForEachEntry(nTypeValue & ~kSubdirectoryFlag, [&](uint32 nBlockId, uint32 nBlockValue)
			{
				if (!(nBlockValue & kSubdirectoryFlag)) return;

				bool bDone = false;
				image.ForEachEntry(nBlockValue & ~kSubdirectoryFlag, [&](uint32, uint32 nLangValue)
				{
					// The retail DLL has one language. Use the first one.
					if (bDone || (nLangValue & kSubdirectoryFlag)) return;
					ReadStringBlock(image, nBlockId, nLangValue, table, bCyrillic);
					bDone = true;
				});
			});
		});
	}

	bool ReadRetailFile(std::vector<uint8>& data)
	{
		ILTStream* pStream = LTNULL;
		if (g_pLTClient->OpenFile(kRetailResourceFile, &pStream) != LT_OK || !pStream)
			return false;
		data.resize(pStream->GetLen());
		pStream->Read(data.data(), (uint32)data.size());
		pStream->Release();
		return true;
	}

	bool ResourceNameIs(const CPEImage& image, uint32 nName, const char* sName)
	{
		if (!(nName & kSubdirectoryFlag)) return false;
		uint32 nOffset = image.ResourceOffset() + (nName & ~kSubdirectoryFlag);
		uint16 nLen;
		if (!image.Read16(nOffset, nLen) || nLen != strlen(sName)) return false;
		for (uint16 i = 0; i < nLen; ++i)
		{
			uint16 ch;
			if (!image.Read16(nOffset + 2 + i * 2, ch) || toupper(ch) != toupper((unsigned char)sName[i]))
				return false;
		}
		return true;
	}

	// A retail TEXT resource is either ANSI or UTF-16LE with a byte order mark.
	std::string DecodeText(const uint8* pData, uint32 nSize)
	{
		std::string s;
		if (nSize >= 2 && pData[0] == 0xFF && pData[1] == 0xFE)
		{
			for (uint32 i = 2; i + 1 < nSize; i += 2)
			{
				uint16 ch = (uint16)(pData[i] | (pData[i + 1] << 8));
				if (!ch) break;
				s.push_back(ToCodePage1252(ch));
			}
		}
		else
		{
			s.assign((const char*)pData, strnlen((const char*)pData, nSize));
		}
		return s;
	}

	bool FindTextResource(const std::vector<uint8>& data, const char* sName, std::string& text)
	{
		CPEImage image(data);
		if (!image.Init()) return false;

		bool bFound = false;
		image.ForEachEntry(0, [&](uint32 nType, uint32 nTypeValue)
		{
			if (bFound || !ResourceNameIs(image, nType, "TEXT") || !(nTypeValue & kSubdirectoryFlag)) return;

			image.ForEachEntry(nTypeValue & ~kSubdirectoryFlag, [&](uint32 nName, uint32 nNameValue)
			{
				if (bFound || !ResourceNameIs(image, nName, sName) || !(nNameValue & kSubdirectoryFlag)) return;

				image.ForEachEntry(nNameValue & ~kSubdirectoryFlag, [&](uint32, uint32 nLangValue)
				{
					if (bFound || (nLangValue & kSubdirectoryFlag)) return;
					uint32 nDataRVA, nDataSize, nDataOffset;
					uint32 nEntry = image.ResourceOffset() + nLangValue;
					if (!image.Read32(nEntry, nDataRVA) || !image.Read32(nEntry + 4, nDataSize) ||
						!image.RVAToOffset(nDataRVA, nDataOffset) || nDataOffset + nDataSize > data.size())
						return;
					text = DecodeText(data.data() + nDataOffset, nDataSize);
					bFound = true;
				});
			});
		});
		return bFound;
	}

	const std::unordered_map<int, std::string>& GetRussianTable()
	{
		static std::unordered_map<int, std::string> s_Table;
		static bool s_bLoaded = false;
		if (s_bLoaded) return s_Table;
		s_bLoaded = true;

		ILTStream* pStream = LTNULL;
		if (g_pLTClient->OpenFile("CRES.LLD", &pStream) != LT_OK || !pStream)
		{
#ifdef __ANDROID__
			fprintf(stderr, "LTRUS: CRES.LLD is not visible in the mounted resource trees\n");
#endif
			return s_Table;
		}
#ifdef __ANDROID__
		fprintf(stderr, "LTRUS: opened CRES.LLD (%u bytes)\n", (uint32)pStream->GetLen());
#endif

		std::vector<uint8> data(pStream->GetLen());
		pStream->Read(data.data(), (uint32)data.size());
		pStream->Release();
		if (!ParseStringTable(data, s_Table, true))
		{
#ifdef __ANDROID__
			fprintf(stderr, "LTRUS: failed to parse CRES.LLD as a PE string table\n");
#else
			g_pLTClient->CPrint("Cannot read the Russian string table of CRES.LLD.");
#endif
			s_Table.clear();
		}
		else
		{
#ifdef __ANDROID__
			fprintf(stderr, "LTRUS: parsed %u Russian strings\n", (uint32)s_Table.size());
#else
			g_pLTClient->CPrint("Read %u Russian strings from CRES.LLD.", (uint32)s_Table.size());
#endif
		}
		return s_Table;
	}

	const std::unordered_map<int, std::string>& GetRetailTable()
	{
		static std::unordered_map<int, std::string> s_Table;
		static bool s_bLoaded = false;
		if (s_bLoaded) return s_Table;
		s_bLoaded = true;

		ILTStream* pStream = LTNULL;
		if (g_pLTClient->OpenFile(kRetailResourceFile, &pStream) != LT_OK || !pStream)
		{
			g_pLTClient->CPrint("Cannot open %s. Mount GameDLL.rez to get the retail dialogue text.", kRetailResourceFile);
			return s_Table;
		}

		std::vector<uint8> data(pStream->GetLen());
		pStream->Read(data.data(), (uint32)data.size());
		pStream->Release();

		if (!ParseStringTable(data, s_Table))
		{
			g_pLTClient->CPrint("Cannot read the string table of %s.", kRetailResourceFile);
		}
		g_pLTClient->CPrint("Read %u strings from %s for the IDs that libCRes lacks.", (uint32)s_Table.size(), kRetailResourceFile);
		return s_Table;
	}
}

namespace
{
	// The Zog CRES.LLD was built against a different TRON.exe resource-ID layout
	// than this checkout. Translate the common main-menu IDs to their actual
	// string-table IDs instead of displaying unrelated strings at the same IDs.
	int RussianResourceId(int nGameId)
	{
		switch (nGameId)
		{
			// Menu labels.
			case IDS_SINGLEPLAYER:   return 75;
			case IDS_MULTIPLAYER:    return 76;
			case IDS_OPTIONS:        return 77;
			case IDS_CREDITS:        return 78;
			case IDS_EXIT:           return 79;
			case IDS_NEWGAME:        return 80;
			case IDS_LOADGAME:       return 81;
			case IDS_SAVEGAME:       return 82;
			case IDS_CUSTOM_LEVEL:   return 83;
			case IDS_DISPLAY:        return 84;
			case IDS_SOUND:          return 85;
			case IDS_KEYBOARD:       return 86;
			case IDS_MOUSE:          return 87;
			case IDS_JOYSTICK:       return 88;
			case IDS_CONTROLS:       return 21;
			case IDS_GAME_OPTIONS:   return 24;
			case IDS_PERFORMANCE:    return 11;
			case IDS_JOYSTICK_USE:   return 15;
			case IDS_RESTOREDEFAULTS:return 89;
			case IDS_CONFIGURE:      return 90;
			case IDS_PROFILE:        return 110;
			case IDS_RESUME:         return 123;
			case IDS_CONTINUE_GAME:  return 124;

			// Screen titles and common option values in the Zog string table.
			case IDS_TITLE_GAME:             return 2;
			case IDS_TITLE_DIFFICULTY:       return 3;
			case IDS_TITLE_OPTIONS:          return 4;
			case IDS_TITLE_NEWGAME:          return 5;
			case IDS_TITLE_LOADGAME:         return 6;
			case IDS_TITLE_SAVEGAME:         return 7;
			case IDS_TITLE_CUSTOMLEVELS:     return 8;
			case IDS_TITLE_DISPLAYOPTIONS:   return 9;
			case IDS_TITLE_TEXTURE:          return 10;
			case IDS_TITLE_PERFORMANCE:      return 11;
			case IDS_TITLE_SOUND:            return 12;
			case IDS_TITLE_KEYBOARD:         return 13;
			case IDS_TITLE_MOUSE:            return 14;
			case IDS_TITLE_JOYSTICK:         return 15;
			case IDS_TITLE_PROFILE:          return 18;
			case IDS_TITLE_CONTROLS:         return 21;
			case IDS_TITLE_CONFIGURE:        return 22;
			case IDS_TITLE_MULTI:            return 23;
			case IDS_TITLE_GAME_OPTIONS:     return 24;
			case IDS_TITLE_ADVDISPLAY:       return 29;
			case IDS_TITLE_EFFECTS:          return 30;
			case IDS_TITLE_JOIN:             return 31;
			case IDS_TITLE_HOST:             return 32;
			case IDS_TITLE_PLAYER_SETUP:     return 34;
			case IDS_TITLE_SYSTEM:           return 40;
			case IDS_TITLE_KEYS:             return 21;
			case IDS_NORMAL:                 return 48;
			case IDS_PERFORMANCE_TEST:      return 49;
			case IDS_CUSTOM:                 return 50;
			case IDS_ON:                     return 51;
			case IDS_OFF:                    return 52;
			case IDS_YES:                    return 53;
			case IDS_NO:                     return 54;
			case IDS_NONE:                   return 55;
			case IDS_FEW:                    return 56;
			case IDS_SOME:                   return 57;
			case IDS_LOTS:                   return 58;
			case IDS_ALL:                    return 59;
			case IDS_CLOSE:                  return 60;
			case IDS_BACK:                   return 62;
			case IDS_CREATE:                 return 63;
			case IDS_LOAD:                   return 64;
			case IDS_DELETE:                 return 65;
			case IDS_OK:                     return 66;
			case IDS_CANCEL:                 return 67;
			case IDS_EMPTY_SLOT:             return 70;
			case IDS_WHEEL_UP:               return 71;
			case IDS_WHEEL_DOWN:             return 72;
			case IDS_NORMALTURN:             return 93;
			case IDS_FASTTURN:               return 94;
			case IDS_LOOKUP:                 return 95;
			case IDS_HELP_PROFILE:           return 111;
			case IDS_HELP_SINGLEPLAYER:      return 140;
			case IDS_HELP_MULTIPLAYER:       return 141;
			case IDS_HELP_OPTIONS:           return 142;
			case IDS_HELP_EXIT:              return 143;
			case IDS_HELP_NEW:               return 144;
			case IDS_HELP_LOAD:              return 145;
			case IDS_HELP_SAVE:              return 146;
			case IDS_HELP_CUSTOM:            return 147;
			case IDS_HELP_PROFILE_CREATE:    return 148;
			case IDS_HELP_BACK:              return 149;
			case IDS_HELP_DIFFICULTY:        return 150;
			case IDS_HELP_DISPLAY:           return 151;
			case IDS_HELP_SOUND:             return 152;
			case IDS_HELP_CONTROLS:          return 153;
			case IDS_HELP_RENDERER:          return 154;
			case IDS_HELP_RESOLUTION:        return 155;
			case IDS_HELP_GAMMA:             return 139;
			case IDS_HELP_CONTINUE_GAME:     return 124;
			default:                         return nGameId;
		}
	}
}

uint32 LoadRussianString(int nId, char* pBuf, uint32 nBufLen)
{
	if (!pBuf || !nBufLen) return 0;
	const std::unordered_map<int, std::string>& table = GetRussianTable();
	auto it = table.find(RussianResourceId(nId));
	if (it == table.end()) return 0;
	uint32 nLen = (uint32)it->second.size();
	if (nLen >= nBufLen) nLen = nBufLen - 1;
	memcpy(pBuf, it->second.data(), nLen);
	pBuf[nLen] = '\0';
	return nLen;
}

uint32 LoadRetailString(int nId, char* pBuf, uint32 nBufLen)
{
	if (!pBuf || !nBufLen) return 0;
	if (LoadRussianString(nId, pBuf, nBufLen)) return (uint32)strlen(pBuf);

	const std::unordered_map<int, std::string>& table = GetRetailTable();
	auto it = table.find(nId);
	if (it == table.end()) return 0;

	uint32 nLen = (uint32)it->second.size();
	if (nLen >= nBufLen) nLen = nBufLen - 1;
	memcpy(pBuf, it->second.data(), nLen);
	pBuf[nLen] = '\0';
	return nLen;
}

const char* LoadRetailText(const char* sName)
{
	static std::unordered_map<std::string, std::string> s_Texts;
	auto it = s_Texts.find(sName);
	if (it != s_Texts.end()) return it->second.c_str();

	std::vector<uint8> data;
	if (!ReadRetailFile(data))
	{
		g_pLTClient->CPrint("Cannot open %s. Mount GameDLL.rez to get the retail text %s.", kRetailResourceFile, sName);
		return LTNULL;
	}
	std::string text;
	if (!FindTextResource(data, sName, text))
	{
		g_pLTClient->CPrint("%s has no TEXT resource %s.", kRetailResourceFile, sName);
		return LTNULL;
	}
	return s_Texts.emplace(sName, std::move(text)).first->second.c_str();
}

uint32 FormatRetailString(int nId, char* pBuf, uint32 nBufLen, int nArg1, int nArg2)
{
	if (!pBuf || !nBufLen) return 0;
	char szFormat[256];
	if (!LoadRetailString(nId, szFormat, sizeof(szFormat)))
	{
		pBuf[0] = 0;
		return 0;
	}

	std::string sOut;
	for (const char* p = szFormat; *p; ++p)
	{
		if (p[0] == '%' && p[1] == '%')
		{
			sOut += '%';
			++p;
			continue;
		}
		// An insert is %<n>!<printf format>!. These strings use d only.
		if (p[0] == '%' && (p[1] == '1' || p[1] == '2') && p[2] == '!')
		{
			const char* pEnd = strchr(p + 3, '!');
			if (pEnd)
			{
				sOut += std::to_string(p[1] == '1' ? nArg1 : nArg2);
				p = pEnd;
				continue;
			}
		}
		sOut += *p;
	}
	strncpy(pBuf, sOut.c_str(), nBufLen - 1);
	pBuf[nBufLen - 1] = 0;
	return (uint32)strlen(pBuf);
}

uint32 FormatRetailText(int nId, char* pBuf, uint32 nBufLen, const char* pszArg1)
{
	if (!pBuf || !nBufLen) return 0;
	char szFormat[512];
	if (!LoadRetailString(nId, szFormat, sizeof(szFormat)))
	{
		pBuf[0] = 0;
		return 0;
	}

	std::string sOut;
	for (const char* p = szFormat; *p; ++p)
	{
		if (p[0] == '%' && p[1] == '%')
		{
			sOut += '%';
			++p;
			continue;
		}
		if (!strncmp(p, "%1!s!", 5))
		{
			sOut += pszArg1 ? pszArg1 : "";
			p += 4;
			continue;
		}
		sOut += *p;
	}
	strncpy(pBuf, sOut.c_str(), nBufLen - 1);
	pBuf[nBufLen - 1] = 0;
	return (uint32)strlen(pBuf);
}

std::string RetailString(int nId)
{
	char szText[512];
	if (!LoadRetailString(nId, szText, sizeof(szText)))
	{
		g_pLTClient->CPrint("RetailStrings: retail string %d is missing.", nId);
		return std::string();
	}
	return szText;
}

void CRetailHelp::Use(uint32 nId)
{
	for (uint32 nUsed : m_Ids)
	{
		if (nUsed == nId)
			return;
	}
	m_Ids.push_back(nId);
}

bool CRetailHelp::Get(uint32 nId, char* pBuf, int nBufLen) const
{
	for (uint32 nUsed : m_Ids)
	{
		if (nUsed == nId)
			return LoadRetailString(nId, pBuf, nBufLen) != 0;
	}
	return false;
}
