// ----------------------------------------------------------------------- //
//
// MODULE  : ScreenGame.cpp
//
// PURPOSE : Interface screen for setting gameplay options
//
// (c) 1999-2001 Monolith Productions, Inc.  All Rights Reserved
//
// ----------------------------------------------------------------------- //

#include "Stdafx.h"
#include "ScreenGame.h"
#include "ScreenMgr.h"
#include "ScreenCommands.h"
#include "ClientRes.h"

#include "GameClientShell.h"
#include "GameSettings.h"


namespace
{
	// Retail CRES string IDs of the game options (CSHELL 0x1005b3a0).
	enum
	{
		kStrHelpDifficulty = 150,
		kStrHelpAlwaysRun = 160,
		kStrInsane = 378,
		kStrDiscAutoAim = 3245,
		kStrHelpDiscAutoAim = 3246,
	};

	int kGap = 0;
	int kWidth = 0;
}

//extern VarTrack	g_vtSubtitles;
VarTrack	g_vtSubtitles;
extern VarTrack g_vtHUDLayout;

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CScreenGame::CScreenGame()
{
	m_nDifficulty = 2;
    m_nSubtitles  = 0;
    m_bGore = LTFALSE;
	m_bAlwaysRun = LTTRUE;
	m_nLayout = 0;
	m_nHeadBob = 0;
	m_nWeaponSway = 0;
	m_nPickupMsgDur = 0;
	m_bObjMessages = LTTRUE;
	m_bLCThirdPersonCam = LTTRUE;
	m_nLCCamSpeed = 2;
	m_nLCCamLag = 5;
	m_bLCDialog = LTTRUE;
	m_bDiscAutoAim = LTFALSE;
}

CScreenGame::~CScreenGame()
{

}

// Build the screen
LTBOOL CScreenGame::Build()
{

	CreateTitle(LocalizedMenuString(IDS_TITLE_GAME_OPTIONS).c_str());

	kGap = g_pLayoutMgr->GetScreenCustomInt(SCREEN_ID_GAME,"ColumnWidth");
	kWidth = g_pLayoutMgr->GetScreenCustomInt(SCREEN_ID_GAME,"SliderWidth");

	// The rows of the retail screen (CSHELL 0x1005b3a7..0x1005b8e5). Retail has no crosshair,
	// blood or objective message rows.
	CLTGUICycleCtrl* pCycle = AddCycle(LocalizedMenuString(IDS_DISPLAY_SUBTITLES).c_str(),IDS_HELP_SUBTITLES,kGap,&m_nSubtitles);
	m_RetailHelp.Use(IDS_HELP_SUBTITLES);
	char szTmp[64];
	strncpy(szTmp, LocalizedMenuString(IDS_OFF).c_str(), sizeof(szTmp) - 1);
	szTmp[sizeof(szTmp) - 1] = '\0';
	pCycle->AddString(szTmp);

	strncpy(szTmp, LocalizedMenuString(IDS_ON).c_str(), sizeof(szTmp) - 1);
	szTmp[sizeof(szTmp) - 1] = '\0';
	pCycle->AddString(szTmp);

	char szYes[16];
	char szNo[16];
	strncpy(szYes, LocalizedMenuString(IDS_YES).c_str(), sizeof(szYes) - 1);
	szYes[sizeof(szYes) - 1] = '\0';
	strncpy(szNo, LocalizedMenuString(IDS_NO).c_str(), sizeof(szNo) - 1);
	szNo[sizeof(szNo) - 1] = '\0';

	//always run
	CLTGUIToggle* pToggle = AddToggle(LocalizedMenuString(IDS_ADVCONTROLS_RUNLOCK).c_str(), kStrHelpAlwaysRun, kGap, &m_bAlwaysRun );
	m_RetailHelp.Use(kStrHelpAlwaysRun);
	pToggle->SetOnString(szYes);
	pToggle->SetOffString(szNo);

	// Add the Difficulty option
	m_pDifficultyCtrl = AddCycle(LocalizedMenuString(IDS_TRON_DIFFICULTY).c_str(),kStrHelpDifficulty,kGap,&m_nDifficulty);
	m_RetailHelp.Use(kStrHelpDifficulty);

    strncpy(szTmp, LocalizedMenuString(IDS_NEW_EASY).c_str(), sizeof(szTmp) - 1); szTmp[sizeof(szTmp) - 1] = '\0';
	m_pDifficultyCtrl->AddString(szTmp);
	
	strncpy(szTmp, LocalizedMenuString(IDS_NEW_MEDIUM).c_str(), sizeof(szTmp) - 1); szTmp[sizeof(szTmp) - 1] = '\0';
	m_pDifficultyCtrl->AddString(szTmp);
	
	strncpy(szTmp, LocalizedMenuString(IDS_NEW_HARD).c_str(), sizeof(szTmp) - 1); szTmp[sizeof(szTmp) - 1] = '\0';
	m_pDifficultyCtrl->AddString(szTmp);

	m_pDifficultyCtrl->AddString(LocalizedMenuString(kStrInsane).c_str());

	// Retail Tron has one HUD layout, and its LayoutName (385) is the string "Server name".
	// A cycle with one wrong choice tells the player nothing, so show the row only for more layouts.
	if (g_pLayoutMgr->GetNumHUDLayouts() > 1)
	{
		pCycle = AddCycle(IDS_HUDLAYOUT,IDS_HELP_HUDLAYOUT,kGap,&m_nLayout);
		for (int hl = 0; hl < g_pLayoutMgr->GetNumHUDLayouts(); hl++)
		{
			char szTmpBuffer[128];
			FormatString(g_pLayoutMgr->GetLayoutName(hl),szTmpBuffer,sizeof(szTmpBuffer));
			pCycle->AddString(szTmpBuffer);
		}
	}
	else
	{
		g_pLTClient->CPrint("CScreenGame: the layout has %d HUD layout, so the Heads-up display row is hidden.", g_pLayoutMgr->GetNumHUDLayouts());
	}


	m_RetailHelp.Use(IDS_HELP_HEADBOB);
	m_RetailHelp.Use(IDS_HELP_WEAPONSWAY);
	m_RetailHelp.Use(IDS_HELP_PICKUP_MSG_DUR);
	CLTGUISlider *pSlider=AddSlider(LocalizedMenuString(IDS_HEADBOB).c_str(), IDS_HELP_HEADBOB, kGap, kWidth, -1, &m_nHeadBob);
	pSlider->SetSliderRange(0, 10);
	pSlider->SetSliderIncrement(1);

	pSlider=AddSlider(LocalizedMenuString(IDS_WEAPONSWAY).c_str(), IDS_HELP_WEAPONSWAY, kGap, kWidth, -1, &m_nWeaponSway);
	pSlider->SetSliderRange(0, 10);
	pSlider->SetSliderIncrement(1);

	pSlider=AddSlider(LocalizedMenuString(IDS_PICKUP_MSG_DUR).c_str(), IDS_HELP_PICKUP_MSG_DUR, kGap, kWidth, -1, &m_nPickupMsgDur);
	pSlider->SetSliderRange(0, 10);
	pSlider->SetSliderIncrement(1);

	pToggle = AddToggle(LocalizedMenuString(kStrDiscAutoAim).c_str(), kStrHelpDiscAutoAim, kGap, &m_bDiscAutoAim);
	m_RetailHelp.Use(kStrHelpDiscAutoAim);
	pToggle->SetOnString(szYes);
	pToggle->SetOffString(szNo);

	m_RetailHelp.Use(IDS_HELP_LC_THIRDPERSON_CAM);
	m_RetailHelp.Use(IDS_HELP_LC_CAM_SPEED);
	m_RetailHelp.Use(IDS_HELP_LC_CAM_DELAY);
	m_RetailHelp.Use(IDS_HELP_LC_DIALOG);
	pToggle = AddToggle(LocalizedMenuString(IDS_LC_THIRDPERSON_CAM).c_str(), IDS_HELP_LC_THIRDPERSON_CAM, kGap, &m_bLCThirdPersonCam );
	pToggle->SetOnString(szYes);
	pToggle->SetOffString(szNo);

	pSlider=AddSlider(LocalizedMenuString(IDS_LC_CAM_SPEED).c_str(), IDS_HELP_LC_CAM_SPEED, kGap, kWidth, -1, &m_nLCCamSpeed);
	pSlider->SetSliderRange(0, 40);
	pSlider->SetSliderIncrement(1);

	pSlider=AddSlider(LocalizedMenuString(IDS_LC_CAM_DELAY).c_str(), IDS_HELP_LC_CAM_DELAY, kGap, kWidth, -1, &m_nLCCamLag);
	pSlider->SetSliderRange(0, 11);
	pSlider->SetSliderIncrement(1);

	pToggle = AddToggle(LocalizedMenuString(IDS_LC_DIALOG).c_str(), IDS_HELP_LC_DIALOG, kGap, &m_bLCDialog );
	pToggle->SetOnString(szYes);
	pToggle->SetOffString(szNo);

	// Make sure to call the base class
	if (! CBaseScreen::Build()) return LTFALSE;

	UseBack(LTTRUE,LTTRUE);
	return LTTRUE;
}

uint32 CScreenGame::OnCommand(uint32 dwCommand, uintptr_t dwParam1, uint32 dwParam2)
{

	switch(dwCommand)
	{
	case CMD_CROSSHAIR:
		{
			m_pScreenMgr->SetCurrentScreen(SCREEN_ID_CROSSHAIR);
			break;
		}
	default:
		return CBaseScreen::OnCommand(dwCommand,dwParam1,dwParam2);
	}
	return 1;
};

void CScreenGame::OnFocus(LTBOOL bFocus)
{
	CUserProfile *pProfile = g_pProfileMgr->GetCurrentProfile();
	if (bFocus)
	{
		pProfile->SetGameOptions();
	
		m_nDifficulty = pProfile->m_nDifficulty;
		m_nSubtitles  = pProfile->m_nSubtitles;
		m_bGore = pProfile->m_bGore;
		m_bAlwaysRun = pProfile->m_bAlwaysRun;
		m_nLayout = pProfile->m_nLayout;
		m_nHeadBob = pProfile->m_nHeadBob;
		m_nWeaponSway = pProfile->m_nWeaponSway;
		m_nPickupMsgDur = pProfile->m_nMsgDur;
		m_bObjMessages = pProfile->m_bObjMessages;
		m_bLCThirdPersonCam = pProfile->m_bLCThirdPersonCam;
		m_nLCCamSpeed = pProfile->m_nLCCamSpeed;
		m_nLCCamLag = pProfile->m_nLCCamLag;
		m_bLCDialog = pProfile->m_bLCDialog;
		m_bDiscAutoAim = pProfile->m_bDiscAutoAim;

        UpdateData(LTFALSE);
	}
	else
	{
		UpdateData();

		pProfile->m_nDifficulty = m_nDifficulty;
		pProfile->m_nSubtitles  = m_nSubtitles;
		pProfile->m_bGore = m_bGore;
		pProfile->m_bAlwaysRun = m_bAlwaysRun;
		pProfile->m_nLayout = m_nLayout;
		pProfile->m_nHeadBob = m_nHeadBob;
		pProfile->m_nWeaponSway = m_nWeaponSway;
		pProfile->m_nMsgDur = m_nPickupMsgDur;
		pProfile->m_bObjMessages = m_bObjMessages;
		pProfile->m_bLCThirdPersonCam = m_bLCThirdPersonCam;
		pProfile->m_nLCCamSpeed = m_nLCCamSpeed;
		pProfile->m_nLCCamLag = m_nLCCamLag;
		pProfile->m_bLCDialog = m_bLCDialog;
		pProfile->m_bDiscAutoAim = m_bDiscAutoAim;

		pProfile->ApplyGameOptions();
		pProfile->Save();

	}
	CBaseScreen::OnFocus(bFocus);
}



void CScreenGame::GetHelpString(uint32 dwHelpId, uint16 nControlIndex, char *buffer, int bufLen)
{
	if (!m_RetailHelp.Get(dwHelpId, buffer, bufLen))
		CBaseScreen::GetHelpString(dwHelpId, nControlIndex, buffer, bufLen);
}
