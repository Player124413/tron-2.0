// ----------------------------------------------------------------------- //
//
// MODULE  : ScreenMouse.cpp
//
// PURPOSE : Interface screen for setting mouse options
//
// (c) 1999-2001 Monolith Productions, Inc.  All Rights Reserved
//
// ----------------------------------------------------------------------- //

#include "Stdafx.h"
#include "ScreenMouse.h"
#include "ScreenMgr.h"
#include "ScreenCommands.h"
#include "RetailStrings.h"
#include "ClientRes.h"
#include "GameSettings.h"
#include "InterfaceMgr.h"

namespace
{
	// Retail CRES help string (CSHELL 0x1006f31a).
	const uint32 kStrHelpSmoothing = 195;

	int kGap = 200;
	int kWidth = 200;

}


//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CScreenMouse::CScreenMouse()
{

    m_bInvertY = LTFALSE;
    m_bInvertLCMouse = LTFALSE;
    m_bMouseLook = LTFALSE;
	m_nInputRate = 0;
	m_nSensitivity = 0;
	m_nVehicleTurn	= 100;

    m_pSensitivityCtrl = LTNULL;
    m_pInputCtrl = LTNULL;


}

CScreenMouse::~CScreenMouse()
{

}

// Build the screen
LTBOOL CScreenMouse::Build()
{
	CreateTitle(LocalizedMenuString(IDS_TITLE_MOUSE).c_str());
	
	kGap = g_pLayoutMgr->GetScreenCustomInt(SCREEN_ID_MOUSE,"ColumnWidth");
#ifdef __ANDROID__
	// Separate Android's larger text from the value/control column.
	kGap += 56;
#endif
	kWidth = g_pLayoutMgr->GetScreenCustomInt(SCREEN_ID_MOUSE,"SliderWidth");

	//Always mouse look
	char szYes[16];
	char szNo[16];
	strncpy(szYes, LocalizedMenuString(IDS_YES).c_str(), sizeof(szYes) - 1);
	szYes[sizeof(szYes) - 1] = '\0';
	strncpy(szNo, LocalizedMenuString(IDS_NO).c_str(), sizeof(szNo) - 1);
	szNo[sizeof(szNo) - 1] = '\0';
	m_RetailHelp.Use(IDS_HELP_MOUSELOOK);
	m_RetailHelp.Use(IDS_HELP_MOUSE_SENSE);
	m_RetailHelp.Use(kStrHelpSmoothing);
	m_RetailHelp.Use(IDS_HELP_INVERTY);
	m_RetailHelp.Use(IDS_HELP_LC_INVERT_MOUSE);
	CLTGUIToggle* pToggle = AddToggle(LocalizedMenuString(IDS_MOUSE_MOUSELOOK).c_str(), IDS_HELP_MOUSELOOK, kGap, &m_bMouseLook );
	pToggle->SetOnString(szYes);
	pToggle->SetOffString(szNo);

	//mouse sensitivity
	m_pSensitivityCtrl= AddSlider(LocalizedMenuString(IDS_MOUSE_SENSITIVITY).c_str(), IDS_HELP_MOUSE_SENSE, kGap, kWidth, -1, &m_nSensitivity);
	m_pSensitivityCtrl->SetSliderRange(0, 10);
	m_pSensitivityCtrl->SetSliderIncrement(1);

	//mouse responsiveness
	m_pInputCtrl=AddSlider(LocalizedMenuString(IDS_MOUSE_INPUTRATE).c_str(), kStrHelpSmoothing, kGap, kWidth, -1,  &m_nInputRate);
	m_pInputCtrl->SetSliderRange(0, 40);
	m_pInputCtrl->SetSliderIncrement(2);

	//invert mouse
	pToggle = AddToggle(LocalizedMenuString(IDS_MOUSE_INVERTYAXIS).c_str(), IDS_HELP_INVERTY, kGap, &m_bInvertY );
	pToggle->SetOnString(szYes);
	pToggle->SetOffString(szNo);

	pToggle = AddToggle(LocalizedMenuString(IDS_LC_INVERT_MOUSE).c_str(), IDS_HELP_LC_INVERT_MOUSE, kGap, &m_bInvertLCMouse );
	pToggle->SetOnString(szYes);
	pToggle->SetOffString(szNo);



	// Make sure to call the base class
	if (! CBaseScreen::Build()) return LTFALSE;

	UseBack(LTTRUE,LTTRUE);
	return LTTRUE;

}

uint32 CScreenMouse::OnCommand(uint32 dwCommand, uintptr_t dwParam1, uint32 dwParam2)
{
	return CBaseScreen::OnCommand(dwCommand,dwParam1,dwParam2);
};



// Change in focus
void CScreenMouse::OnFocus(LTBOOL bFocus)
{
	CUserProfile *pProfile = g_pProfileMgr->GetCurrentProfile();
	if (bFocus)
	{
		pProfile->SetMouse();
		m_bMouseLook = pProfile->m_bMouseLook;
		m_bInvertY = pProfile->m_bInvertY;
		m_bInvertLCMouse = pProfile->m_bInvertLCMouse;

		m_nInputRate = pProfile->m_nInputRate;

		m_nSensitivity = pProfile->m_nSensitivity;

		m_nVehicleTurn = pProfile->m_nVehicleTurn;

        UpdateData(LTFALSE);
	}
	else
	{
		UpdateData();

		pProfile->m_bMouseLook = m_bMouseLook;
		pProfile->m_bInvertY = m_bInvertY;
		pProfile->m_bInvertLCMouse = m_bInvertLCMouse;
		pProfile->m_nInputRate = m_nInputRate;
		pProfile->m_nSensitivity = m_nSensitivity;
		pProfile->m_nVehicleTurn = m_nVehicleTurn;

		pProfile->ApplyMouse();
		pProfile->Save();
	}
	CBaseScreen::OnFocus(bFocus);
}
void CScreenMouse::GetHelpString(uint32 dwHelpId, uint16 nControlIndex, char *buffer, int bufLen)
{
	if (!m_RetailHelp.Get(dwHelpId, buffer, bufLen))
		CBaseScreen::GetHelpString(dwHelpId, nControlIndex, buffer, bufLen);
}
