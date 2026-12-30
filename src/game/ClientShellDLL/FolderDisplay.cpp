// FolderDisplay.cpp: implementation of the CFolderDisplay class.
//
//////////////////////////////////////////////////////////////////////
#include "stdafx.h"
#include "FolderDisplay.h"
#include "FolderMgr.h"
#include "FolderCommands.h"
#include "ClientRes.h"

#include "GameClientShell.h"
#include "GameSettings.h"
extern CGameClientShell* g_pGameClientShell;
#ifdef NOLFSRC_MODERN
// M-P1-06, M-P1-22, M-P1-10: the window mode, Intel graphics fix
#include "cshell/p1_modern.h"
#include "cshell/p8_vr.h"
#ifdef NOLFSRC_MODERN
#include "cshell/p3_ui.h"
#endif
#endif

namespace
{
	void AreYouSureCallBack(LTBOOL bReturn, void *pData)
	{
		CFolderDisplay *pThisFolder = (CFolderDisplay *)pData;
		if (pThisFolder)
		{
			pThisFolder->ConfirmHardwareCursor(bReturn);
		}
	}
}

//helper function used for sorting
int FolderDisplayCompare( const void *arg1, const void *arg2 )
{
	FolderDisplayResolution *pRes1=(FolderDisplayResolution *)arg1;
	FolderDisplayResolution *pRes2=(FolderDisplayResolution *)arg2;

	if (pRes1->m_dwWidth < pRes2->m_dwWidth)
	{
		return -1;
	}
	else if (pRes1->m_dwWidth > pRes2->m_dwWidth)
	{
		return 1;
	}
	else
	{
		if ( pRes1->m_dwHeight < pRes2->m_dwHeight )
		{
			return -1;
		}
		else if ( pRes1->m_dwHeight > pRes2->m_dwHeight )
		{
			return 1;
		}
		else
		{
			if ( pRes1->m_dwBitDepth < pRes2->m_dwBitDepth )
			{
				return -1;
			}
			else if ( pRes1->m_dwBitDepth > pRes2->m_dwBitDepth )
			{
				return 1;
			}

		}
	}

	return 0;
}



//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CFolderDisplay::CFolderDisplay()
{

    m_bTexture32    =   LTFALSE;
	m_bEscape		=	LTFALSE;

    m_pRendererLabel    = LTNULL;
    m_pResolutionLabel  = LTNULL;
    m_pRendererCtrl     = LTNULL;
    m_pResolutionCtrl   = LTNULL;
	m_pHardwareCursor	= LTNULL;
#ifdef NOLFSRC_MODERN
	// M-P1-06, M-P1-22, M-P1-10: the window mode, Intel graphics fix
	m_nP1WindowMode		= P1_WINDOW_FULLSCREEN;
	m_pP1WindowModeCtrl	= LTNULL;
	m_nP8MenuSize		= 100;
	m_bP1ForceModeSet	= LTFALSE;
	m_bP1IntelFix		= LTFALSE;
	m_pP1IntelFixCtrl	= LTNULL;
#endif
}

#ifdef NOLF_NATIVE
// M-P1-28: on a phone, a handheld (1) or a headset by itself (2) the
// resolution is one of three by name, or the device's own (ScreenQuality)
extern "C" int  plat_Handheld();
extern "C" void plat_QualitySize(int nQuality, int* w, int* h);
extern "C" void plat_VRQuality(int nQuality);
extern "C" void plat_VRMenuSize(int nPercent);
static int P8MenuSize()		// M-P8-34: how large the menus' picture is in a headset
{
	int n = GetConsoleInt("VRMenuSize", 100);
	return n < 40 || n > 150 ? 100 : n;
}
static int P1Quality()
{
	int n = GetConsoleInt("ScreenQuality", 0);
	return n < 0 || n > 3 ? 0 : n;
}
#endif

CFolderDisplay::~CFolderDisplay()
{

}

// Build the folder
LTBOOL CFolderDisplay::Build()
{

	CreateTitle(IDS_TITLE_DISPLAYOPTIONS);

//	m_pRendererLabel = AddTextItem(IDS_DISPLAY_RENDERER,	FOLDER_CMD_DISPLAY, IDS_HELP_RENDERER, LTTRUE);
//	if (m_pRendererLabel)
//	{
//        m_pRendererLabel->Enable(LTFALSE);
//	}

	// Build the array of renderers
	BuildRendererArray();

	// Add the "renderer" option
#ifdef NOLFSRC_MODERN
    m_pRendererCtrl = AddCycleItem(IDS_DISPLAY_RENDERER,IDS_HELP_RENDERER,P3_MenuLen(175)-25,25,LTNULL);
#else
    m_pRendererCtrl = AddCycleItem(IDS_DISPLAY_RENDERER,IDS_HELP_RENDERER,100,25,LTNULL);
#endif

	unsigned int i;
	for (i=0; i < m_rendererArray.GetSize(); i++)
	{
		// Load the renderer formating text.  This is "Renderer: [%s - %s]" in English
        HSTRING hRendererFormat=g_pLTClient->FormatString(IDS_DMODE_RENDERER, m_rendererArray[i].m_renderDll, m_rendererArray[i].m_description);
		m_pRendererCtrl->AddString(hRendererFormat);
        g_pLTClient->FreeString(hRendererFormat);
	}

//	m_pResolutionLabel = AddTextItem(IDS_DISPLAY_RESOLUTION,	FOLDER_CMD_RESOLUTION, IDS_HELP_RESOLUTION, LTTRUE);
//	if (m_pResolutionLabel)
//	{
//		m_pResolutionLabel->Enable(LTFALSE);
//	}

	// Add the "resolution" control
#ifdef NOLFSRC_MODERN
#ifdef NOLF_NATIVE
    m_pResolutionCtrl = AddCycleItem(IDS_DISPLAY_RESOLUTION,plat_Handheld() ? IDS_P1_HELP_QUALITY : IDS_HELP_RESOLUTION,P3_MenuLen(175)-25,25,LTNULL, LTFALSE);
#else
    m_pResolutionCtrl = AddCycleItem(IDS_DISPLAY_RESOLUTION,IDS_HELP_RESOLUTION,P3_MenuLen(175)-25,25,LTNULL, LTFALSE);
#endif
#else
    m_pResolutionCtrl = AddCycleItem(IDS_DISPLAY_RESOLUTION,IDS_HELP_RESOLUTION,150,25,LTNULL, LTFALSE);
#endif

	// Setup the resolution control based on the currently selected renderer
	SetupResolutionCtrl();

#ifdef NOLFSRC_MODERN
	// M-P1-06, M-P1-22: the window mode: full screen, a window, or a
	// borderless window (at the desktop's resolution, so the resolution
	// list is greyed out for it)
#ifdef NOLFSRC_MODERN
	m_pP1WindowModeCtrl = AddCycleItem(IDS_P1_WINDOWMODE,IDS_P1_HELP_WINDOWMODE,P3_MenuLen(175)-25,25,&m_nP1WindowMode);
#else
	m_pP1WindowModeCtrl = AddCycleItem(IDS_P1_WINDOWMODE,IDS_P1_HELP_WINDOWMODE,175,25,&m_nP1WindowMode);
#endif
	m_pP1WindowModeCtrl->AddString(IDS_P1_WINDOW_FULLSCREEN);
	m_pP1WindowModeCtrl->AddString(IDS_P1_WINDOW_WINDOWED);
	m_pP1WindowModeCtrl->AddString(IDS_P1_WINDOW_BORDERLESS);
	m_pP1WindowModeCtrl->NotifyOnChange(FOLDER_CMD_UPDATE,this);
#ifdef NOLF_NATIVE
	if (P8VR_On())		// M-P8-34
	{
		CSliderCtrl* pSize = AddSlider(IDS_P1_MENUSIZE,IDS_P1_HELP_MENUSIZE,P3_MenuLen(175),200,&m_nP8MenuSize);
		pSize->SetSliderRange(40,150);
		pSize->SetSliderIncrement(10);
		pSize->SetNumericDisplay(LTTRUE);
	}
#endif
#endif
#ifdef NOLFSRC_MODERN
	CToggleCtrl *pToggle = AddToggle(IDS_DISPLAY_TEXTURE,IDS_HELP_TEXTUREDEPTH,P3_MenuLen(175),&m_bTexture32);
#else
	CToggleCtrl *pToggle = AddToggle(IDS_DISPLAY_TEXTURE,IDS_HELP_TEXTUREDEPTH,175,&m_bTexture32);
#endif
	pToggle->SetOnString(IDS_DISPLAY_32BIT);
	pToggle->SetOffString(IDS_DISPLAY_16BIT);

#ifdef NOLFSRC_MODERN
	m_pHardwareCursor = AddToggle(IDS_HARDWARE_CURSOR,IDS_HELP_HARDWARE_CURSOR,P3_MenuLen(175),&m_bHardwareCursor);
#else
	m_pHardwareCursor = AddToggle(IDS_HARDWARE_CURSOR,IDS_HELP_HARDWARE_CURSOR,175,&m_bHardwareCursor);
#endif
	m_pHardwareCursor->SetOnString(IDS_ON);
	m_pHardwareCursor->SetOffString(IDS_OFF);
	
#ifdef NOLFSRC_MODERN
	// M-P1-10: Intel graphics fix, for d3d7.ren only (P1UpdateIntelFix)
#ifdef NOLF_NATIVE
	if (!P8VR_On())		// M-P8-34: (its place is needed there)
	{
#endif
#ifdef NOLFSRC_MODERN
	m_pP1IntelFixCtrl = AddToggle(IDS_P1_INTELFIX,IDS_P1_HELP_INTELFIX,P3_MenuLen(175),&m_bP1IntelFix);
#else
	m_pP1IntelFixCtrl = AddToggle(IDS_P1_INTELFIX,IDS_P1_HELP_INTELFIX,175,&m_bP1IntelFix);
#endif
	m_pP1IntelFixCtrl->SetOnString(IDS_ON);
	m_pP1IntelFixCtrl->SetOffString(IDS_OFF);
#ifdef NOLF_NATIVE
	}
#endif
#endif


	CalculateLastDrawn();


 	// Make sure to call the base class
	if (!CBaseFolder::Build()) return LTFALSE;

	UseBack(LTTRUE,LTTRUE);

	return LTTRUE;

}

void CFolderDisplay::Escape()
{
	m_bEscape = LTTRUE;
	CBaseFolder::Escape();
}

#ifdef NOLFSRC_MODERN
// Whether there is a resolution to choose
static LTBOOL P1ResolutionOn(int nWindowMode)
{
#ifdef NOLF_NATIVE
	if (plat_Handheld())
		return LTTRUE;
#endif
	return nWindowMode != P1_WINDOW_BORDERLESS && !P8VR_On();
}
#endif

uint32 CFolderDisplay::OnCommand(uint32 dwCommand, uint32 dwParam1, uint32 dwParam2)
{
#ifdef NOLFSRC_MODERN
	// M-P1-22: a borderless window is at the desktop's resolution
	if (dwCommand == FOLDER_CMD_UPDATE)
	{
		UpdateData();
		if (m_pResolutionCtrl)
			m_pResolutionCtrl->Enable(P1ResolutionOn(m_nP1WindowMode));
		return 1;
	}
#endif
	return CBaseFolder::OnCommand(dwCommand,dwParam1,dwParam2);
};

// Setup the resolution control based on the currently selected resolution
void CFolderDisplay::SetupResolutionCtrl()
{
	if (!m_pRendererCtrl || !m_pResolutionCtrl)
	{
		return;
	}
#ifdef NOLF_NATIVE
	if (plat_Handheld())				// M-P1-28
	{
		m_pResolutionCtrl->RemoveAll();
		m_pResolutionCtrl->AddString(IDS_P1_QUALITY_AUTO);
		m_pResolutionCtrl->AddString(IDS_P1_QUALITY_PERFORMANCE);
		m_pResolutionCtrl->AddString(IDS_P1_QUALITY_QUALITY);
		m_pResolutionCtrl->AddString(IDS_P1_QUALITY_ENHANCED);
		m_pResolutionCtrl->SetSelIndex(P1Quality());
		return;
	}
#endif


	// Get the selected renderer
	int nRendererIndex=m_pRendererCtrl->GetSelIndex();
	int nResolutionIndex=m_pResolutionCtrl->GetSelIndex();

	// Clear the current resolutions
	m_pResolutionCtrl->RemoveAll();
    uint32 dwOldWidth=0;
    uint32 dwOldHeight=0;
    uint32 dwOldBitDepth=0;
    uint32 dwCurWidth = 0;
    uint32 dwCurHeight = 0;
    uint32 dwCurBitDepth = 0;
	int	 nNewRes = 0;

	// Get the number of resolutions
	if (nRendererIndex < 0 || nRendererIndex > (int)m_rendererArray.GetSize()-1)
	{
		return;
	}

	unsigned int nResolutions=m_rendererArray[nRendererIndex].m_resolutionArray.GetSize();

	if ((unsigned int)nResolutionIndex < nResolutions)
	{
		dwOldWidth=m_rendererArray[nRendererIndex].m_resolutionArray[nResolutionIndex].m_dwWidth;
		dwOldHeight=m_rendererArray[nRendererIndex].m_resolutionArray[nResolutionIndex].m_dwHeight;
		dwOldBitDepth=m_rendererArray[nRendererIndex].m_resolutionArray[nResolutionIndex].m_dwBitDepth;
	}


	// Add each resolution
	unsigned int i;
	for (i=0; i < nResolutions; i++)
	{
        uint32 dwWidth=m_rendererArray[nRendererIndex].m_resolutionArray[i].m_dwWidth;
        uint32 dwHeight=m_rendererArray[nRendererIndex].m_resolutionArray[i].m_dwHeight;
        uint32 dwBitDepth=m_rendererArray[nRendererIndex].m_resolutionArray[i].m_dwBitDepth;

        if (    LTDIFF(dwWidth,dwOldWidth) <= LTDIFF(dwCurWidth,dwOldWidth) &&
                LTDIFF(dwHeight,dwOldHeight) <= LTDIFF(dwCurHeight,dwOldHeight) &&
                LTDIFF(dwBitDepth,dwOldBitDepth) < LTDIFF(dwCurBitDepth,dwOldBitDepth)
				)
		{
			nNewRes = i;
			dwCurWidth = dwWidth;
			dwCurHeight = dwHeight;
			dwCurBitDepth = dwBitDepth;
		}
		// Load the resolution format string.  This is "Resolution: [%dx%dx%d]" in English
        HSTRING hResolutionFormat=g_pLTClient->FormatString(IDS_DMODE_RESOLUTION, dwWidth, dwHeight, dwBitDepth);
		m_pResolutionCtrl->AddString(hResolutionFormat);
        g_pLTClient->FreeString(hResolutionFormat);
	}

	m_pResolutionCtrl->SetSelIndex(nNewRes);

}

// Build the array of renderers
void CFolderDisplay::BuildRendererArray()
{
	// Clear the current renderer arrays
	unsigned int i;
	for (i=0; i < m_rendererArray.GetSize(); i++)
	{
		m_rendererArray[i].m_resolutionArray.SetSize(0);
	}
	m_rendererArray.SetSize(0);

	// Build the list of render modes
    RMode *pRenderModes=g_pLTClient->GetRenderModes();
#ifdef NOLFSRC_MODERN
	// M-P1-07: the mode in use
	RMode p1InUse;
	if (g_pLTClient->GetRenderMode(&p1InUse) != LT_OK)
	{
		p1InUse.m_BitDepth = 0;
	}
#endif

	// Iterate through the list of render modes adding each one to the array
	RMode *pCurrentMode=pRenderModes;
    while (pCurrentMode != LTNULL)
	{
		if (pCurrentMode->m_Width >= 640 && pCurrentMode->m_Height >= 480)
		{
#ifdef NOLFSRC_MODERN
			// M-P1-07: every aspect ratio (wide screens' native modes), but
			// no 16-bit modes -- unless it is the one in use, so that
			// opening this folder does not change the mode by itself
			if (pCurrentMode->m_BitDepth == 16 &&
				!(pCurrentMode->m_Width == p1InUse.m_Width &&
				  pCurrentMode->m_Height == p1InUse.m_Height &&
				  p1InUse.m_BitDepth == 16))
#else
			// disallow non-standard aspect ratios
			uint32 testWidth = (pCurrentMode->m_Height * 4 / 3);
			if (pCurrentMode->m_Width != testWidth)
#endif
			{
			
				// Go to the next render mode
				pCurrentMode=pCurrentMode->m_pNext;
				continue;
			}

			// Get the index for this renderer
			int nRenderIndex=GetRendererIndex(pCurrentMode);

			// Check to see if we need to add this renderer
			if (nRenderIndex == -1)
			{
				FolderDisplayRenderer renderer;

				renderer.m_bHardware=pCurrentMode->m_bHardware;
				_mbscpy((unsigned char*)renderer.m_renderDll, (const unsigned char*)pCurrentMode->m_RenderDLL);
				_mbscpy((unsigned char*)renderer.m_description, (const unsigned char*)pCurrentMode->m_Description);
				_mbscpy((unsigned char*)renderer.m_internalName, (const unsigned char*)pCurrentMode->m_InternalName);

				m_rendererArray.Add(renderer);
				nRenderIndex=m_rendererArray.GetSize()-1;
			}

			// Add the display resolutions for this renderer
			FolderDisplayResolution resolution;
			resolution.m_dwWidth=pCurrentMode->m_Width;
			resolution.m_dwHeight=pCurrentMode->m_Height;
			resolution.m_dwBitDepth=pCurrentMode->m_BitDepth;

			m_rendererArray[nRenderIndex].m_resolutionArray.Add(resolution);
		}

		// Go to the next render mode
		pCurrentMode=pCurrentMode->m_pNext;
	}

	// Free the linked list of render modes
    g_pLTClient->RelinquishRenderModes(pRenderModes);

	// Sort the render resolution based on screen width and height
	for (i=0; i < m_rendererArray.GetSize(); i++)
	{
		SortRenderModes(i);
	}
}

// Sort the render resolution based on screen width and height
void CFolderDisplay::SortRenderModes(int nRendererIndex)
{
	// Build a temporary array of render modes
	int nResolutions=m_rendererArray[nRendererIndex].m_resolutionArray.GetSize();
	if ( nResolutions < 1 )
	{
		return;
	}

	FolderDisplayResolution *pResolutions = debug_newa(FolderDisplayResolution, nResolutions);

	int i;
	for (i=0; i < nResolutions; i++)
	{
		pResolutions[i]=m_rendererArray[nRendererIndex].m_resolutionArray[i];
	}

	// Sort the array
	qsort(pResolutions, nResolutions, sizeof(FolderDisplayResolution), FolderDisplayCompare);

	// Clear the current renderer resolutions array
	m_rendererArray[nRendererIndex].m_resolutionArray.SetSize(0);

	// Copy the sorted array back to the resolutions array
	for (i=0; i < nResolutions; i++)
	{
		m_rendererArray[nRendererIndex].m_resolutionArray.Add(pResolutions[i]);
	}

	debug_deletea(pResolutions);
}

// Returns an index into m_rendererArray for this renderer.
// -1 is returned if it cannot be found
int CFolderDisplay::GetRendererIndex(RMode *pMode)
{
	_ASSERT(pMode);
	if (!pMode)
	{
		return -1;
	}

	// Find out if this renderer already exists in the array
	int nRenderIndex=-1;

	unsigned int i;
	for (i=0; i < m_rendererArray.GetSize(); i++)
	{
		if (_mbsicmp((const unsigned char*)m_rendererArray[i].m_description, (const unsigned char*)pMode->m_Description) == 0 &&
			_mbsicmp((const unsigned char*)m_rendererArray[i].m_renderDll, (const unsigned char*)pMode->m_RenderDLL) == 0)
		{
			nRenderIndex=i;
			break;
		}
	}

	return nRenderIndex;
}

// Sets the renderer
LTBOOL CFolderDisplay::SetRenderer(int nRendererIndex, int nResolutionIndex)
{
	// Get the new renderer structure
	RMode newMode=GetRendererModeStruct(nRendererIndex, nResolutionIndex);
#ifdef NOLFSRC_MODERN
	// M-P1-22: a borderless window is at the desktop's resolution
	if (m_nP1WindowMode == P1_WINDOW_BORDERLESS)
	{
		int nDeskW, nDeskH;
		P1Window_DesktopSize(&nDeskW, &nDeskH);
		newMode.m_Width  = (uint32)nDeskW;
		newMode.m_Height = (uint32)nDeskH;
	}
#endif
#ifdef NOLF_NATIVE
	// M-P1-28: the size that the name stands for.  A headset's eyes take it by
	// themselves; its flat picture stays as it is
	if (plat_Handheld())
	{
		int nQuality = nResolutionIndex < 0 || nResolutionIndex > 3 ? 0 : nResolutionIndex, w, h;
		WriteConsoleInt("ScreenQuality", nQuality);
		if (g_pLTClient->GetRenderMode(&newMode) != LT_OK)
			return LTFALSE;
		newMode.m_pNext = LTNULL;
		if (plat_Handheld() == 2)
			plat_VRQuality(nQuality);
		else
		{
			plat_QualitySize(nQuality, &w, &h);
			newMode.m_Width  = (uint32)w;
			newMode.m_Height = (uint32)h;
		}
	}
#endif

	// If the current renderer is the same as the one we are changing to, then don't set the renderer!
	RMode currentMode;
    if (g_pLTClient->GetRenderMode(&currentMode) == LT_OK)
	{
#ifdef NOLFSRC_MODERN
		// M-P1-06: switching to or from a window needs the mode set again
		if (IsRendererEqual(&newMode, &currentMode) && !m_bP1ForceModeSet)
#else
		if (IsRendererEqual(&newMode, &currentMode))
#endif
		{
            return LTFALSE;
		}
	}

	// Set the renderer mode
    g_pInterfaceMgr->SetSwitchingRenderModes(LTTRUE);
    g_pLTClient->SetRenderMode(&newMode);
    g_pInterfaceMgr->SetSwitchingRenderModes(LTFALSE);



	// Write the renderer information to the autoexec.cfg file
	char szTemp[256];
	sprintf(szTemp, "+RenderDll %s\0", newMode.m_RenderDLL);
    g_pLTClient->RunConsoleString(szTemp);

	sprintf(szTemp, "+CardDesc %s\0", newMode.m_InternalName);
    g_pLTClient->RunConsoleString(szTemp);

	sprintf(szTemp, "+screenwidth %d\0", newMode.m_Width);
    g_pLTClient->RunConsoleString(szTemp);

	sprintf(szTemp, "+screenheight %d\0", newMode.m_Height);
    g_pLTClient->RunConsoleString(szTemp);

	sprintf(szTemp, "+bitdepth %d\0", newMode.m_BitDepth);
    g_pLTClient->RunConsoleString(szTemp);


	g_pInterfaceMgr->ScreenDimsChanged();
	g_pInterfaceMgr->InitCursor();


    return LTTRUE;
}

// Gets a RMode structure based on a renderer index and a resolution index
RMode CFolderDisplay::GetRendererModeStruct(int nRendererIndex, int nResolutionIndex)
{
	// Copy the renderer information from the renderer structure to the temporary RMode structure
	RMode mode;
#ifdef NOLFSRC_MODERN
	// Nothing selected, on a screen smaller than every mode listed: the mode
	// in use, which is then left as it is
	if (nRendererIndex < 0 || nRendererIndex >= (int)m_rendererArray.GetSize() ||
		nResolutionIndex < 0 || nResolutionIndex >= (int)m_rendererArray[nRendererIndex].m_resolutionArray.GetSize())
	{
		g_pLTClient->GetRenderMode(&mode);
		mode.m_pNext = LTNULL;
		return mode;
	}
#endif
	mode.m_bHardware=m_rendererArray[nRendererIndex].m_bHardware;

	_mbscpy((unsigned char*)mode.m_RenderDLL, (const unsigned char*)m_rendererArray[nRendererIndex].m_renderDll);
	_mbscpy((unsigned char*)mode.m_InternalName, (const unsigned char*)m_rendererArray[nRendererIndex].m_internalName);
	_mbscpy((unsigned char*)mode.m_Description, (const unsigned char*)m_rendererArray[nRendererIndex].m_description);

	FolderDisplayResolution resolution=m_rendererArray[nRendererIndex].m_resolutionArray[nResolutionIndex];
	mode.m_Width=resolution.m_dwWidth;
	mode.m_Height=resolution.m_dwHeight;
	mode.m_BitDepth=resolution.m_dwBitDepth;

    mode.m_pNext=LTNULL;

	return mode;
}

// Returns TRUE if two renderers are the same
LTBOOL CFolderDisplay::IsRendererEqual(RMode *pRenderer1, RMode *pRenderer2)
{
	_ASSERT(pRenderer1);
	_ASSERT(pRenderer2);

	if (_mbsicmp((const unsigned char*)pRenderer1->m_RenderDLL, (const unsigned char*)pRenderer2->m_RenderDLL) != 0)
	{
        return LTFALSE;
	}

	if (_mbsicmp((const unsigned char*)pRenderer1->m_InternalName, (const unsigned char*)pRenderer2->m_InternalName) != 0)
	{
        return LTFALSE;
	}

	if (_mbsicmp((const unsigned char*)pRenderer1->m_Description, (const unsigned char*)pRenderer2->m_Description) != 0)
	{
        return LTFALSE;
	}

	if (pRenderer1->m_Width != pRenderer2->m_Width)
	{
        return LTFALSE;
	}

	if (pRenderer1->m_Height != pRenderer2->m_Height)
	{
        return LTFALSE;
	}

	if (pRenderer1->m_BitDepth != pRenderer2->m_BitDepth)
	{
        return LTFALSE;
	}

    return LTTRUE;
}

// Called when the folder gains or focus
void CFolderDisplay::OnFocus(LTBOOL bFocus)
{
	CGameSettings *pSettings = g_pInterfaceMgr->GetSettings();

	if (bFocus)
	{
		m_bEscape = LTFALSE;

		m_bHardwareCursor = (GetConsoleInt("HardwareCursor",0) > 0 && GetConsoleInt("DisableHardwareCursor",0) == 0);
		m_pHardwareCursor->Enable(GetConsoleInt("DisableHardwareCursor",0) == 0);
#ifdef NOLFSRC_MODERN
		// M-P1-06, M-P1-22, M-P1-10: the window mode, Intel graphics fix
		m_nP1WindowMode = P1Window_GetMode();
#ifdef NOLF_NATIVE
		m_nP8MenuSize = P8MenuSize();
#endif
		m_pResolutionCtrl->Enable(m_nP1WindowMode != P1_WINDOW_BORDERLESS);
#ifdef NOLF_NATIVE
		// M-P8-01: the headset has a size of its own
		m_pResolutionCtrl->Enable(P1ResolutionOn(m_nP1WindowMode));
		m_pP1WindowModeCtrl->Enable(plat_Handheld() == 2 || (!P8VR_On() && !plat_Handheld()));	// M-P1-30
#endif
		m_bP1IntelFix = P1Config_IntelFixOn();
#endif

		// The current render mode
		RMode currentMode;
		g_pLTClient->GetRenderMode(&currentMode);

		// Set the renderer controls so that they match the currently selected renderer
		unsigned int n;
		for (n=0; n < m_rendererArray.GetSize(); n++)
		{
			unsigned int i;
			for (i=0; i < m_rendererArray[n].m_resolutionArray.GetSize(); i++)
			{
				RMode mode=GetRendererModeStruct(n, i);

				if (IsRendererEqual(&currentMode, &mode))
				{
					// Set the renderer index
					m_pRendererCtrl->SetSelIndex(n);

					// Setup the resolution control
					SetupResolutionCtrl();

					// Set the resolution index
#ifdef NOLF_NATIVE
					if (!plat_Handheld())	// (its list is another)
#endif
					m_pResolutionCtrl->SetSelIndex(i);
				}
			}
		}
#ifdef NOLFSRC_MODERN
		// M-P1-22: a mode not in the list (16-bit, from the command line)
		// left the first renderer selected, which leaving the folder then
		// set; take the renderer in use, at the size in use if listed.
		RMode p1Selected = GetRendererModeStruct(m_pRendererCtrl->GetSelIndex(), m_pResolutionCtrl->GetSelIndex());
		if (!IsRendererEqual(&currentMode, &p1Selected))
		{
			for (n = 0; n < m_rendererArray.GetSize(); n++)
			{
				if (m_rendererArray[n].m_resolutionArray.GetSize() == 0)
					continue;

				RMode p1Mode = GetRendererModeStruct(n, 0);
				if (_mbsicmp((const unsigned char*)p1Mode.m_RenderDLL, (const unsigned char*)currentMode.m_RenderDLL) != 0 ||
					_mbsicmp((const unsigned char*)p1Mode.m_Description, (const unsigned char*)currentMode.m_Description) != 0)
					continue;

				m_pRendererCtrl->SetSelIndex(n);
				SetupResolutionCtrl();

				unsigned int i;
				for (i = 0; i < m_rendererArray[n].m_resolutionArray.GetSize(); i++)
				{
					p1Mode = GetRendererModeStruct(n, i);
					if (p1Mode.m_Width == currentMode.m_Width && p1Mode.m_Height == currentMode.m_Height)
					{
#ifdef NOLF_NATIVE
						if (!plat_Handheld())	// (its list is another)
#endif
						m_pResolutionCtrl->SetSelIndex(i);
						break;
					}
				}
				break;
			}
		}
#endif
#ifdef NOLF_NATIVE
		if (plat_Handheld())
			m_pResolutionCtrl->SetSelIndex(P1Quality());
#endif
		m_bTexture32 = pSettings->GetBoolVar("32BitTextures");
	

        UpdateData(LTFALSE);
		SetSelection(1);
#ifdef NOLFSRC_MODERN
		// M-P1-10: the Intel graphics fix is for d3d7.ren only
		P1UpdateIntelFix();
#endif

	}
	else
	{
		UpdateData();


		if (m_bEscape)
		{
			LTBOOL bTexture32 = pSettings->GetBoolVar("32BitTextures");

			WriteConsoleInt("HardwareCursor",(int)m_bHardwareCursor);
#ifdef NOLFSRC_MODERN
			// M-P1-10: Intel graphics fix -- no light scaling, the tint as
			// an overlay
			if (P1Config_IntelFixOn() != (m_bP1IntelFix ? true : false))
			{
				WriteConsoleInt("EnableLightScale",!m_bP1IntelFix);
				WriteConsoleInt("EnableScreenTinting",!m_bP1IntelFix);
				g_pGameClientShell->GetLightScaleMgr()->Enable();
			}
			// M-P1-06, M-P1-22: the window mode takes effect by setting the
			// mode again
#ifdef NOLF_NATIVE
			// M-P8-34: at once, as the page is left (a slider that moves under the
			// hand that points at it cannot be set)
			if (P8VR_On() && P8MenuSize() != m_nP8MenuSize)
			{
				WriteConsoleInt("VRMenuSize",m_nP8MenuSize);
				plat_VRMenuSize(m_nP8MenuSize);
			}
#endif
			if (P1Window_GetMode() != m_nP1WindowMode)
			{
				P1Window_SetMode(m_nP1WindowMode);
				m_bP1ForceModeSet = LTTRUE;
#ifdef NOLF_NATIVE
				// M-P1-30: the headset's picture is not started anew for it
				if (plat_Handheld() == 2)
					m_bP1ForceModeSet = LTFALSE;
#endif
			}
#endif

			pSettings->SetBoolVar("32BitTextures",m_bTexture32);


			LTBOOL bRebind = (bTexture32 != m_bTexture32);

			// Set the render mode if we are losing focus
			if (m_pRendererCtrl && m_pResolutionCtrl)
			{

				int oldMO = (int)pSettings->GetFloatVar("MipmapOffset");

				LTBOOL bSet = SetRenderer(m_pRendererCtrl->GetSelIndex(), m_pResolutionCtrl->GetSelIndex());
#ifdef NOLFSRC_MODERN
				// M-P1-06: windowed mode
				m_bP1ForceModeSet = LTFALSE;

				// M-P1-10: the Intel graphics fix follows the renderer
				if (bSet)
					g_pGameClientShell->GetLightScaleMgr()->Enable();
#endif

				// If we didn't switch resolutions and the mipmap offset changed, rebind textures.
				if(!bSet)
				{
					int curMO = (int)pSettings->GetFloatVar("MipmapOffset");
					if(curMO != oldMO)
					{
						bRebind = LTTRUE;
					}
				}
			}
			if (bRebind)
			{

                g_pLTClient->Start3D();
                g_pLTClient->StartOptimized2D();

				g_pInterfaceResMgr->DrawMessage(GetSmallFont(),IDS_REBINDING_TEXTURES);

                g_pLTClient->EndOptimized2D();
                g_pLTClient->End3D();
                g_pLTClient->FlipScreen(0);
				g_pLTClient->RunConsoleString("RebindTextures");

			}
				
		}

		if (GetConsoleInt("BitDepth",16) == 16)
			WriteConsoleInt("DrawPortals",0);
		else if ((GetConsoleInt("BitDepth",16) == 32) && (GetConsoleInt("PerformanceLevel",1) == 2))
			WriteConsoleInt("DrawPortals",1);

        g_pLTClient->WriteConfigFile("autoexec.cfg");


	}
	CBaseFolder::OnFocus(bFocus);
}

#ifdef NOLFSRC_MODERN
// M-P1-10: the Intel graphics fix works around Intel's DirectX 7 driver,
// which only d3d7.ren draws through: the toggle is greyed out for any
// other renderer selected (and the fix does not apply there, P1Config_*).
void CFolderDisplay::P1UpdateIntelFix()
{
	if (!m_pP1IntelFixCtrl || !m_pRendererCtrl)
		return;

	int nRenderer = m_pRendererCtrl->GetSelIndex();
	bool bD3D7 = nRenderer >= 0 && nRenderer < (int)m_rendererArray.GetSize() &&
		P1Config_IntelFixRenderer(m_rendererArray[nRenderer].m_renderDll);

	m_pP1IntelFixCtrl->Enable(bD3D7 ? LTTRUE : LTFALSE);
}
#endif

// Returns the currently selected resolution
FolderDisplayResolution CFolderDisplay::GetCurrentSelectedResolution()
{
	int nRendererIndex=m_pRendererCtrl->GetSelIndex();
	int nResolutionIndex=m_pResolutionCtrl->GetSelIndex();

	_ASSERT(nRendererIndex >= 0 && nResolutionIndex >= 0);
	if (nRendererIndex >= 0 && nResolutionIndex >= 0)
		return m_rendererArray[nRendererIndex].m_resolutionArray[nResolutionIndex];
#ifdef NOLFSRC_MODERN
	else if (m_rendererArray.GetSize() == 0 || m_rendererArray[0].m_resolutionArray.GetSize() == 0)
	{
		FolderDisplayResolution none;	// (no mode is listed)
		memset(&none, 0, sizeof(none));
		return none;
	}
#endif
	else
		return m_rendererArray[0].m_resolutionArray[0];
}

// Set the resolution for the resolution control.  If it cannot be found the
// next highest resolution is selected.
void CFolderDisplay::SetCurrentCtrlResolution(FolderDisplayResolution resolution)
{
	int nCurrentRenderer=m_pRendererCtrl->GetSelIndex();
#ifdef NOLFSRC_MODERN
	if (nCurrentRenderer < 0 || nCurrentRenderer >= (int)m_rendererArray.GetSize())
		return;
#endif

	// Go through the resolutions searching for a match
	unsigned int i;
	for (i=0; i < m_rendererArray[nCurrentRenderer].m_resolutionArray.GetSize(); i++)
	{
		FolderDisplayResolution searchRes=m_rendererArray[nCurrentRenderer].m_resolutionArray[i];

		if (resolution.m_dwWidth == searchRes.m_dwWidth &&
			resolution.m_dwHeight == searchRes.m_dwHeight &&
			resolution.m_dwBitDepth == searchRes.m_dwBitDepth)
		{
			m_pResolutionCtrl->SetSelIndex(i);
			return;
		}
	}

	// Since an exact match wasn't found, set it to the next highest resolution
	for (i=0; i < m_rendererArray[nCurrentRenderer].m_resolutionArray.GetSize(); i++)
	{
		FolderDisplayResolution searchRes=m_rendererArray[nCurrentRenderer].m_resolutionArray[i];

		if (resolution.m_dwWidth > searchRes.m_dwWidth ||
			resolution.m_dwHeight > searchRes.m_dwHeight &&
			resolution.m_dwBitDepth == searchRes.m_dwBitDepth)
		{
			if (i > 0)
			{
				m_pResolutionCtrl->SetSelIndex(i-1);
			}
			else
			{
				m_pResolutionCtrl->SetSelIndex(0);
			}
			return;
		}
	}
}


/******************************************************************/
LTBOOL CFolderDisplay::OnLButtonUp(int x, int y)
{
	// Get the control that the click was on
	int nControlIndex=0;
	if (GetControlUnderPoint(x, y, &nControlIndex))
	{
		CLTGUICtrl* pCtrl = GetControl(nControlIndex);
		if (m_pCaptureCtrl && pCtrl != m_pCaptureCtrl)
            return LTFALSE;
		// If the mouse is over the same control now as it was when the down message was called
		// then send the "enter" message to the control.
		if (nControlIndex == m_nLMouseDownItemSel)
		{
			if (pCtrl->IsEnabled() )
			{
				if (pCtrl == m_pRendererCtrl)
				{
					// Get the current resolution
					FolderDisplayResolution currentResolution=GetCurrentSelectedResolution();
                    LTBOOL handled = pCtrl->OnLButtonUp(x, y);
					if (handled)
					{
						SetupResolutionCtrl();
#ifdef NOLFSRC_MODERN
						// M-P1-10: the Intel graphics fix is for d3d7.ren only
						P1UpdateIntelFix();
#endif

						// Set the resolution for the control
						SetCurrentCtrlResolution(currentResolution);
					}
					return handled;
				}
				else if (pCtrl == m_pHardwareCursor)
				{
					return OnRight();
				}
				else
				{
					SetSelection(nControlIndex);
					return CBaseFolder::OnLButtonUp(x,y);
				}
			}

		}
	}
	else
	{
		m_nLMouseDownItemSel= kNoSelection;
	}
    return LTFALSE;
}


/******************************************************************/
LTBOOL CFolderDisplay::OnRButtonUp(int x, int y)
{
	// Get the control that the click was on
	int nControlIndex=0;
	if (GetControlUnderPoint(x, y, &nControlIndex))
	{
		CLTGUICtrl* pCtrl = GetControl(nControlIndex);
		if (m_pCaptureCtrl && pCtrl != m_pCaptureCtrl)
            return LTFALSE;

		// If the mouse is over the same control now as it was when the down message was called
		// then send the "left" message to the control.
		if (nControlIndex == m_nRMouseDownItemSel)
		{
			if (pCtrl->IsEnabled())
			{
				if (GetSelectedControl() == m_pRendererCtrl)
				{

					// Get the current resolution
					FolderDisplayResolution currentResolution=GetCurrentSelectedResolution();
                    LTBOOL handled = pCtrl->OnRButtonUp(x,y);
					if (handled)
					{
						SetupResolutionCtrl();
#ifdef NOLFSRC_MODERN
						// M-P1-10: the Intel graphics fix is for d3d7.ren only
						P1UpdateIntelFix();
#endif
						// Set the resolution for the control
						SetCurrentCtrlResolution(currentResolution);
					}
					return handled;
				}
				else if (pCtrl == m_pHardwareCursor)
				{
					return OnLeft();
				}
				else
				{
					SetSelection(nControlIndex);
					return CBaseFolder::OnRButtonUp(x,y);
				}
			}
		}
	}
	else
	{
		m_nRMouseDownItemSel= kNoSelection;
	}
    return LTFALSE;
}


LTBOOL CFolderDisplay::OnLeft()
{
	if (!CBaseFolder::OnLeft()) return LTFALSE;
#ifdef NOLFSRC_MODERN
	// M-P1-10: the Intel graphics fix is for d3d7.ren only
	if (GetSelectedControl() == m_pRendererCtrl)
		P1UpdateIntelFix();
#endif
	if (GetSelectedControl() == m_pHardwareCursor)
	{
		m_pHardwareCursor->UpdateData(LTTRUE);
		if (m_bHardwareCursor)
		{
			HSTRING hString = g_pLTClient->FormatString(IDS_CONFIRM_CURSOR);
			g_pInterfaceMgr->ShowMessageBox(hString,LTMB_YESNO,AreYouSureCallBack,this,LTFALSE,LTFALSE);
			g_pLTClient->FreeString(hString);
		}
		else
		{
			g_pInterfaceMgr->UseHardwareCursor(LTFALSE);
			WriteConsoleInt("HardwareCursor",0);
		}
	}
	return LTTRUE;
}
LTBOOL CFolderDisplay::OnRight()
{
	if (!CBaseFolder::OnRight()) return LTFALSE;
#ifdef NOLFSRC_MODERN
	// M-P1-10: the Intel graphics fix is for d3d7.ren only
	if (GetSelectedControl() == m_pRendererCtrl)
		P1UpdateIntelFix();
#endif
	if (GetSelectedControl() == m_pHardwareCursor)
	{
		m_pHardwareCursor->UpdateData(LTTRUE);
		if (m_bHardwareCursor)
		{
			HSTRING hString = g_pLTClient->FormatString(IDS_CONFIRM_CURSOR);
			g_pInterfaceMgr->ShowMessageBox(hString,LTMB_YESNO,AreYouSureCallBack,this,LTFALSE,LTFALSE);
			g_pLTClient->FreeString(hString);
		}
		else
		{
			g_pInterfaceMgr->UseHardwareCursor(LTFALSE);
			WriteConsoleInt("HardwareCursor",0);
		}
	}
	return LTTRUE;
}
LTBOOL CFolderDisplay::OnEnter()
{
	return CBaseFolder::OnEnter();
}


void CFolderDisplay::ConfirmHardwareCursor(LTBOOL bReturn)
{
	UpdateData(LTTRUE);
	m_bHardwareCursor = bReturn;
	g_pInterfaceMgr->UseHardwareCursor(m_bHardwareCursor);
	WriteConsoleInt("HardwareCursor",(int)m_bHardwareCursor);
	UpdateData(LTFALSE);
}

