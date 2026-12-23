// ----------------------------------------------------------------------- //
//
// MODULE  : GameButeMgr.cpp
//
// PURPOSE : GameButeMgr - Implementation
//
// CREATED : 03/30/99
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "GameButeMgr.h"

#define BUTE_DEBUG_LEVEL		5

#if defined(NOLF_NATIVE) && defined(_CLIENTBUILD)
// The modern build's menus need a few sections of layout.txt and a
// jukebox.txt that an original game directory does not have: they are in
// the program, and used where the game's files have none.
#include "nolf_gamedata.h"

static bool GBM_IsFile(const char* sFile, const char* sName)
{
	const char* p = strrchr(sFile, '\\');
	return !_stricmp(p ? p + 1 : sFile, sName);
}

static bool GBM_HasTag(const char* pData, unsigned long uLen, const char* pTag)
{
	unsigned long n = strlen(pTag);
	for (unsigned long i = 0; i + n <= uLen; i++)
	{
		if (pData[i] == '[' && !_strnicmp(pData + i, pTag, n))
			return true;
	}
	return false;
}
#endif

void GBM_DisplayError(const char* szMsg)
{
    LTFLOAT fVal = 0.0f;

#ifdef _CLIENTBUILD

    if (!g_pLTClient) return;

    HCONSOLEVAR hVar = g_pLTClient->GetConsoleVar("DebugLevel");
	if(hVar)
	{
        fVal = g_pLTClient->GetVarValueFloat(hVar);
	}
#else

    if (!g_pLTServer) return;

    HCONVAR hVar = g_pLTServer->GetGameConVar("DebugLevel");
	if (hVar)
	{
        fVal = g_pLTServer->GetVarValueFloat(hVar);
	}
#endif

	if (fVal >= BUTE_DEBUG_LEVEL)
	{
#ifdef _CLIENTBUILD
        if (g_pLTClient)
		{
            g_pLTClient->CPrint((char*)szMsg);
		}
#else
        if (g_pLTServer)
		{
            g_pLTServer->CPrint((char*)szMsg);
		}
#endif
	}
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CGameButeMgr::Parse()
//
//	PURPOSE:	Parse from a rez file
//
// ----------------------------------------------------------------------- //

LTBOOL CGameButeMgr::Parse(ILTCSBase *pInterface, const char* sButeFile)
{
	// Sanity checks...

    if (!sButeFile)	return(LTFALSE);


	BOOL bRet = TRUE;

	// NOTE!!! When _REZFILE is defined, this code will need to be 
	// updated to support being called from DEdit!!!!
	// (from a IObjectPlugin::PreHook_EditStringList() call)...

#if !defined(_REZFILE)

	// If we're going to allow the bute file to be saved by the game, it must
	// be read in from a file (not a .rez file)...

	// Append the NOLF directory onto the filename if this file is normally
	// stored in the .rez file...

	if (m_bInRezFile)
	{
		m_strAttributeFile.Format("NOLF\\%s", sButeFile);
	}
	else
	{
		m_strAttributeFile.Format("%s", sButeFile);
	}


	if (m_pCryptKey)
	{
		bRet = m_buteMgr.Parse(m_strAttributeFile, m_pCryptKey);
	}
	else
	{
		bRet = m_buteMgr.Parse(m_strAttributeFile);
	}

	return bRet;

#endif  // !_REZFILE

	m_strAttributeFile = sButeFile;

	// Open the file...

	char sConstFile[256];
	strncpy(sConstFile, sButeFile, 255);

    ILTStream* pDStream;

    LTRESULT dr = pInterface->OpenFile(sConstFile, &pDStream);

#if defined(NOLF_NATIVE) && defined(_CLIENTBUILD)
	if (dr != LT_OK && GBM_IsFile(sButeFile, "jukebox.txt"))
	{
		unsigned long uSize = sizeof(s_NativeJukebox) - 1;
		char* pText = debug_newa(char, uSize);
		memcpy(pText, s_NativeJukebox, uSize);
		bRet = m_buteMgr.Parse(pText, uSize);
		debug_deletea(pText);
		return bRet;
	}
#endif

    if (dr != LT_OK)
	{
		char sError[512];
		sprintf(sError,"ERROR CGameButeMgr couldn't open file %s!",sButeFile);
		GBM_DisplayError(sError);

#ifdef _CLIENTBUILD
        g_pLTClient->ShutdownWithMessage(sError);
#endif
		return(FALSE);
	}


	// Read the file...

	unsigned long uLen = pDStream->GetLen();

	char* pData = debug_newa(char, uLen);
	if (!pData)
	{
		pDStream->Release();
		GBM_DisplayError("CGameButeMgr couldn't allocate data for stream.");
		return(FALSE);
	}

	pDStream->Read(pData, uLen);

#if defined(NOLF_NATIVE) && defined(_CLIENTBUILD)
	if (!m_pCryptKey && GBM_IsFile(sButeFile, "layout.txt"))
	{
		for (int i = 0; i < (int)(sizeof(s_NativeLayout) / sizeof(s_NativeLayout[0])); i++)
		{
			if (GBM_HasTag(pData, uLen, s_NativeLayout[i].pTag))
				continue;
			unsigned long uMore = strlen(s_NativeLayout[i].pText);
			char* pAll = debug_newa(char, uLen + 2 + uMore);
			memcpy(pAll, pData, uLen);
			memcpy(pAll + uLen, "\r\n", 2);
			memcpy(pAll + uLen + 2, s_NativeLayout[i].pText, uMore);
			debug_deletea(pData);
			pData = pAll;
			uLen += 2 + uMore;
		}
	}
#endif


	// Parse the file...

	if (m_pCryptKey)
	{
		bRet = m_buteMgr.Parse(pData, uLen, m_pCryptKey);
	}
	else
	{
		bRet = m_buteMgr.Parse(pData, uLen);
	}


	// Clean up...

	pDStream->Release();
	debug_deletea(pData);


	// Check for an error...

	if (!bRet)
	{
		TRACE("CGameButeMgr::Parse() ERROR!\n");
		return(FALSE);
	}


	// All done...

	return(TRUE);
}