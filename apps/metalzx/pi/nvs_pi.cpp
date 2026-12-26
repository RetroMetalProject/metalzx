// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 David Crespo Tascón
//
// NVS for ESPectrum on the Pi: its settings (Config, about 60 keys) in a text file on the
// card, pi_settings_path() ("SD:/APPS/<slot>/nvs.txt"), one "namespace key=value" a line. Read once at
// nvs_flash_init; nvs_commit writes the whole file (beside it, then put in its place). Every value is
// kept as text: a number is read back by the typed getter that asks for it.
#include "espidf_pi.h"

#include <map>
#include <string>
#include <stdio.h>
#include <stdlib.h>
#include <circle/logger.h>
#include "rmfatfs.h"
#include "pi_port.h"

static const char From[] = "nvs";

static std::map<std::string, std::string> s_Values;	// "namespace key" -> value
static bool s_bLoaded;
static std::string s_Namespace[8];			// by handle - 1
static bool s_bDirty;

static void Load (void)
{
	if (s_bLoaded)
	{
		return;
	}
	s_bLoaded = true;
	FIL File;
	if (f_open (&File, pi_settings_path (), FA_READ) != FR_OK)
	{
		CLogger::Get ()->Write (From, LogNotice, "%s: none yet", pi_settings_path ());
		return;
	}
	char Line[512];
	while (f_gets (Line, sizeof Line, &File) != 0)
	{
		char *pEnd = Line + strlen (Line);
		while (pEnd > Line && (pEnd[-1] == '\n' || pEnd[-1] == '\r'))
		{
			*--pEnd = '\0';
		}
		char *pEqual = strchr (Line, '=');
		if (Line[0] == '#' || pEqual == 0)
		{
			continue;
		}
		*pEqual = '\0';
		s_Values[Line] = pEqual + 1;
	}
	f_close (&File);
	CLogger::Get ()->Write (From, LogNotice, "%s: %u values", pi_settings_path (), (unsigned) s_Values.size ());
}

static bool Save (void)
{
	std::string Temp = pi_settings_path ();
	Temp += ".tmp";
	FIL File;
	if (f_open (&File, Temp.c_str (), FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
	{
		CLogger::Get ()->Write (From, LogError, "%s: cannot write", Temp.c_str ());
		return false;
	}
	f_puts ("# ESPectrum's settings (its NVS), written by METALZX (apps/metalzx)\n", &File);
	for (const auto &Entry : s_Values)
	{
		f_puts (Entry.first.c_str (), &File);
		f_putc ('=', &File);
		f_puts (Entry.second.c_str (), &File);
		f_putc ('\n', &File);
	}
	const bool bOK = f_close (&File) == FR_OK;
	if (bOK)
	{
		f_unlink (pi_settings_path ());
		f_rename (Temp.c_str (), pi_settings_path ());
	}

	return bOK;
}

static std::string Key (nvs_handle_t Handle, const char *pKey)
{
	return (Handle >= 1 && Handle <= 8 ? s_Namespace[Handle - 1] : std::string ("?")) + " " + pKey;
}

static const std::string *Find (nvs_handle_t Handle, const char *pKey)
{
	const auto It = s_Values.find (Key (Handle, pKey));
	return It != s_Values.end () ? &It->second : 0;
}

esp_err_t nvs_flash_init (void)
{
	Load ();
	return ESP_OK;
}

esp_err_t nvs_flash_erase (void)
{
	s_Values.clear ();
	s_bDirty = true;
	return ESP_OK;
}

esp_err_t nvs_open (const char *pNamespace, nvs_open_mode_t Mode, nvs_handle_t *pHandle)
{
	Load ();
	for (unsigned i = 0; i < 8; i++)
	{
		if (s_Namespace[i] == pNamespace || s_Namespace[i].empty ())
		{
			s_Namespace[i] = pNamespace;
			*pHandle = i + 1;
			return ESP_OK;
		}
	}

	return ESP_ERR_NO_MEM;
}

void nvs_close (nvs_handle_t Handle)
{
}

esp_err_t nvs_commit (nvs_handle_t Handle)
{
	if (!s_bDirty)
	{
		return ESP_OK;
	}
	s_bDirty = false;

	return Save () ? ESP_OK : ESP_FAIL;
}

esp_err_t nvs_erase_key (nvs_handle_t Handle, const char *pKey)
{
	s_bDirty |= s_Values.erase (Key (Handle, pKey)) != 0;
	return ESP_OK;
}

esp_err_t nvs_erase_all (nvs_handle_t Handle)
{
	const std::string Prefix = Key (Handle, "");
	for (auto It = s_Values.begin (); It != s_Values.end (); )
	{
		It = It->first.compare (0, Prefix.size (), Prefix) == 0 ? s_Values.erase (It) : ++It;
	}
	s_bDirty = true;
	return ESP_OK;
}

esp_err_t nvs_get_str (nvs_handle_t Handle, const char *pKey, char *pValue, size_t *pLength)
{
	const std::string *pFound = Find (Handle, pKey);
	if (pFound == 0)
	{
		return ESP_ERR_NVS_NOT_FOUND;
	}
	if (pValue == 0)
	{
		*pLength = pFound->size () + 1;		// the size it needs, with the terminator
		return ESP_OK;
	}
	if (*pLength < pFound->size () + 1)
	{
		return ESP_ERR_NVS_INVALID_LENGTH;
	}
	memcpy (pValue, pFound->c_str (), pFound->size () + 1);
	*pLength = pFound->size () + 1;

	return ESP_OK;
}

esp_err_t nvs_set_str (nvs_handle_t Handle, const char *pKey, const char *pValue)
{
	std::string &rValue = s_Values[Key (Handle, pKey)];
	if (rValue != pValue)
	{
		rValue = pValue;
		s_bDirty = true;
	}
	return ESP_OK;
}

template <typename T> static esp_err_t GetNumber (nvs_handle_t Handle, const char *pKey, T *pValue)
{
	const std::string *pFound = Find (Handle, pKey);
	if (pFound == 0)
	{
		return ESP_ERR_NVS_NOT_FOUND;
	}
	*pValue = (T) strtoll (pFound->c_str (), 0, 10);
	return ESP_OK;
}

template <typename T> static esp_err_t SetNumber (nvs_handle_t Handle, const char *pKey, T Value)
{
	char Text[24];
	snprintf (Text, sizeof Text, "%lld", (long long) Value);
	return nvs_set_str (Handle, pKey, Text);
}

esp_err_t nvs_get_u8 (nvs_handle_t h, const char *k, uint8_t *p)	{ return GetNumber (h, k, p); }
esp_err_t nvs_set_u8 (nvs_handle_t h, const char *k, uint8_t v)		{ return SetNumber (h, k, v); }
esp_err_t nvs_get_i8 (nvs_handle_t h, const char *k, int8_t *p)		{ return GetNumber (h, k, p); }
esp_err_t nvs_set_i8 (nvs_handle_t h, const char *k, int8_t v)		{ return SetNumber (h, k, v); }
esp_err_t nvs_get_u16 (nvs_handle_t h, const char *k, uint16_t *p)	{ return GetNumber (h, k, p); }
esp_err_t nvs_set_u16 (nvs_handle_t h, const char *k, uint16_t v)	{ return SetNumber (h, k, v); }
esp_err_t nvs_get_i16 (nvs_handle_t h, const char *k, int16_t *p)	{ return GetNumber (h, k, p); }
esp_err_t nvs_set_i16 (nvs_handle_t h, const char *k, int16_t v)	{ return SetNumber (h, k, v); }
esp_err_t nvs_get_u32 (nvs_handle_t h, const char *k, uint32_t *p)	{ return GetNumber (h, k, p); }
esp_err_t nvs_set_u32 (nvs_handle_t h, const char *k, uint32_t v)	{ return SetNumber (h, k, v); }
esp_err_t nvs_get_i32 (nvs_handle_t h, const char *k, int32_t *p)	{ return GetNumber (h, k, p); }
esp_err_t nvs_set_i32 (nvs_handle_t h, const char *k, int32_t v)	{ return SetNumber (h, k, v); }
