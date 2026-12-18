/*
    ###################################################################################
    GUI.cpp
    GUI for PRooFPS-dd
    Made by PR00F88, West Whiskhyll Entertainment
    2024
    ###################################################################################
*/

#include "stdafx.h"  // PCH
#include "GUI.h"

#include <cassert>
#include <numeric>

#include "Consts.h"
#include "MapItem.h"
#include "Maps.h"
#include "Player.h"
#include "PlayerHandling.h"
#include "PRooFPS-dd-packet.h"
#include "WeaponHandling.h"


static constexpr float fEmbeddedDefaultFontSizePixels = 13.f; /* Dear ImGui's embedded ProggyClean.ttf is also loaded with size 13 by default */
static constexpr float fDefaultFontSizePixels = 20.f;
static constexpr float fDefaultFontSizeMarkdownPixels = 14.f;
static constexpr float fDefaultFontSizeMarkdownH3Pixels = fDefaultFontSizeMarkdownPixels;

static const ImVec4 imClrTableRowHighlightedVec4(100 / 255.f, 50 / 255.f, 30 / 255.f, 0.7f); /* bg color for typically 1 row within a table to be highlighted */

static constexpr float fGameInfoPagesStartX = 20.f;

constexpr char* const szBrowserDialogTitle = "Open in Web Browser?";


// openUrlInBrowser() code copied from Dear ImGui web demo: https://github.com/pthom/imgui/blob/DemoCodeDocking/imgui_demo.cpp
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#elif defined(_WIN32)
// windows.h is included thru PCH using winproof88.h
//#include <windows.h>
#include <Shellapi.h>
#elif defined(__APPLE__)
#include <TargetConditionals.h>
#endif
static void openUrlInBrowser(const char* url)
{
#if defined(__EMSCRIPTEN__)
    char js_command[1024];
    snprintf(js_command, 1024, "window.open(\"%s\");", url);
    emscripten_run_script(js_command);
#elif defined(_WIN32)
    ShellExecute(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL);
#elif TARGET_OS_IPHONE
    // Nothing on iOS
#elif TARGET_OS_OSX
    char cmd[1024];
    snprintf(cmd, 1024, "open %s", url);
    system(cmd);
#elif defined(__linux__)
    char cmd[1024];
    snprintf(cmd, 1024, "xdg-open %s", url);
    system(cmd);
#endif
}

// will render the dialog in each frame after browseToUrl(url, true) opens the dialog.
static void browseOpenDialogHandler(const char* url)
{
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    static std::string sBrowserDialogId;
    sBrowserDialogId = std::string(szBrowserDialogTitle) + "##" + url;
    if (ImGui::BeginPopupModal(sBrowserDialogId.c_str(), NULL, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("The game will open this in your web browser.");

        if (ImGui::Button("OK", ImVec2(120, 0)))
        {
            openUrlInBrowser(url);
            ImGui::CloseCurrentPopup();
        }

        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0)))
        {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

// If no need to show a confirmation dialog to the user before opening the URL, then:
// - just call browseToUrl(url, false).
// 
// If you need to show a confirmation dialog to the user before opening the URL, then:
// Use together with browseOpenDialogHandler():
// - call browseToUrl(url, true) once when user clicks on a URL,
// - call browseOpenDialogHandler(url) in every frame unconditionally with same url right after the browseToUrl() handling.
// - url shall be the same URL in the consecutive browseToUrl() and browseOpenDialogHandler() calls.
static void browseToUrl(const char* url, bool bAskForConfirmation)
{
    if (strncmp(url, "http", strlen("http")) != 0)
    {
        return;
    }

    if (!bAskForConfirmation)
    {
        openUrlInBrowser(url);
        return;
    }

    static std::string sBrowserDialogId;
    sBrowserDialogId = std::string(szBrowserDialogTitle) + "##" + url;
    ImGui::OpenPopup(sBrowserDialogId.c_str());
}


/*
    Useful Dear ImGui links:
        - https://github.com/ocornut/imgui/tree/master/docs
        - https://github.com/ocornut/imgui/blob/master/docs/FAQ.md
        - https://github.com/ocornut/imgui/wiki/Useful-Extensions
        - https://github.com/pthom/imgui_bundle/
        - https://github.com/pthom/hello_imgui
        - Interactive online manual: https://pthom.github.io/imgui_manual_online/manual/imgui_manual.html
        - GUI Editors:
        - online: https://raa.is/ImStudio/
        - https://github.com/Half-People/HImGuiEditor/tree/main
        - https://github.com/tpecholt/imrad
        - https://github.com/Code-Building/ImGuiBuilder
        - https://github.com/iamclint/ImGuiDesigner
*/


// ############################### PUBLIC ################################


/**
* @return The Buy menu's submenu that is used by the user to send this packet.
*         Only by knowing the submenu, we can know exactly which functionality (MsgUserInGameMenuCmd::getBuyMenuSelectedItem())
*         is requested by the user.
*/
proofps_dd::GUI::BuyMenuPage proofps_dd::GUI::getBuyMenuSubMenu(const pge_network::PgePacket& pkt)
{
    // TODO: later we should offset pMsgApp because other messages might be already inside this pkt!
    const proofps_dd::MsgUserInGameMenuCmd& msgUserInGameMenuCmd = pge_network::PgePacket::getMsgAppDataFromPkt<const proofps_dd::MsgUserInGameMenuCmd>(pkt);

    assert((msgUserInGameMenuCmd.m_iInGameSubMenu > static_cast<int>(BuyMenuPage::None)) &&
        msgUserInGameMenuCmd.m_iInGameSubMenu < static_cast<int>(BuyMenuPage::COUNT)); // crash in debug: submenu shall be properly set already!

    return static_cast<GUI::BuyMenuPage>(msgUserInGameMenuCmd.m_iInGameSubMenu);
}

proofps_dd::GUI& proofps_dd::GUI::getGuiInstance(
    PGE& pge,
    proofps_dd::CameraHandling& camera,
    proofps_dd::Config& config,
    proofps_dd::Maps& maps,
    proofps_dd::Networking& networking,
    std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>& mapPlayers,
    proofps_dd::PlayerHandling& playerHandling,
    const PgeObjectPool<proofps_dd::Smoke>& smokes,
    proofps_dd::Sounds& sounds)
{
    // we are expecting a PGE instance which is also static since PGE is singleton, it looks ok a singleton object saves ref to a singleton object ...
    // Note that the following should not be touched here as they are not fully constructed when we are here:
    // config, maps, networking, pge
    // But they can be used in other functions.
    static GUI m_guiInstance;
    m_pCamera = &camera;
    m_pPge = &pge;
    m_pConfig = &config;
    m_pMaps = &maps;
    m_pNetworking = &networking;
    m_pMapPlayers = &mapPlayers;
    m_pPlayerHandling = &playerHandling;
    m_pSmokes = &smokes;
    m_pSounds = &sounds;
    return m_guiInstance;
}

const char* proofps_dd::GUI::getLoggerModuleName()
{
    return "GUI";
}

CConsole& proofps_dd::GUI::getConsole()
{
    return CConsole::getConsoleInstance(getLoggerModuleName());
}

ImVec4 proofps_dd::GUI::getImVec4fromPureColor(const PureColor& pureColor)
{
    return ImVec4(
        pureColor.getRedAsFloat(),
        pureColor.getGreenAsFloat(), 
        pureColor.getBlueAsFloat(), 
        pureColor.getAlphaAsFloat());
}

void proofps_dd::GUI::initialize()
{
    // these are cannot be null since they point to always-existing instances when getGuiInstance() is called, and GUI is part of their owner: class PRooFPSddPGE.
    // TODO: change these to ref
    assert(m_pPge);
    assert(m_pMaps);
    assert(m_pMapPlayers);

    resetMenuStates(false);

    m_fScalingFactor = m_pPge->getPure().getWindow().getClientHeight() / 768.f;

    if (!init2dObjects(m_fScalingFactor))
    {
        getConsole().EOLn("GUI::%s(): init2dObjects() failed!", __func__);
        return;
    }

    if (!initFonts(m_fScalingFactor))
    {
        getConsole().EOLn("GUI::%s(): initFonts() failed!", __func__);
        return;
    }

    m_sAvailableMapsListForForceSelectComboBox.clear();
    // we force-create a string from empty " " and append it, otherwise the extra NULL char wont be appended.
    // We are force-inserting the extra NULL characters into the string because this will be actually handled by a multi-element array by Dear ImGUI
    m_sAvailableMapsListForForceSelectComboBox += std::string(" ") + '\0'; // this first elem represents the not-selected map
    for (const auto& sMapName : m_pMaps->getMapcycle().availableMapsNoChangingGet())
    {
        m_sAvailableMapsListForForceSelectComboBox += sMapName + '\0';
        //m_sAvailableMapsListForMapcycleListBox += sMapName + '\0';
    }

    // no need to initialize Dear ImGui since its resources are managed by PURE/PGE
    const ImVec4 imColorDefaultGreen(100 / 255.f, 114 / 255.f, 63 / 255.f, 1.f);
    const ImVec4 imColorHoveredGray(0.59f, 0.59f, 0.59f, 1.f);
    const ImVec4 imColorActiveGray(0.71f, 0.71f, 0.71f, 1.f);
    ImGuiStyle& style = ImGui::GetStyle();
    style.Colors[ImGuiCol_Text] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
    style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.06f, 0.06f, 0.06f, 1.00f);
    style.Colors[ImGuiCol_ChildBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    style.Colors[ImGuiCol_PopupBg] = ImVec4(0.08f, 0.08f, 0.08f, 1.00f);
    style.Colors[ImGuiCol_Border] = ImVec4(0.43f, 0.43f, 0.50f, 0.50f);
    style.Colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.23f, 0.26f, 0.14f, 1.00f);
    style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.38f, 0.38f, 0.38f, 1.00f);
    style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.54f, 0.54f, 0.54f, 1.00f);
    style.Colors[ImGuiCol_TitleBg] = ImVec4(0.04f, 0.04f, 0.04f, 1.00f);
    style.Colors[ImGuiCol_TitleBgActive] = imColorDefaultGreen;
    style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.00f, 0.00f, 0.00f, 1.00f);
    style.Colors[ImGuiCol_MenuBarBg] = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);
    style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.02f, 0.02f, 0.02f, 1.00f);
    style.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.31f, 0.31f, 0.31f, 1.00f);
    style.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.41f, 0.41f, 0.41f, 1.00f);
    style.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.51f, 0.51f, 0.51f, 1.00f);
    style.Colors[ImGuiCol_CheckMark] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
    style.Colors[ImGuiCol_SliderGrab] = imColorDefaultGreen;
    style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(60 / 255.f, 74 / 255.f, 23 / 255.f, 1.f);
    style.Colors[ImGuiCol_Button] = imColorDefaultGreen;
    style.Colors[ImGuiCol_ButtonHovered] = imColorHoveredGray;
    style.Colors[ImGuiCol_ButtonActive] = imColorActiveGray;
    style.Colors[ImGuiCol_Header] = imColorDefaultGreen;
    style.Colors[ImGuiCol_HeaderHovered] = imColorHoveredGray;
    style.Colors[ImGuiCol_HeaderActive] = imColorActiveGray;
    style.Colors[ImGuiCol_Separator] = imColorDefaultGreen;
    style.Colors[ImGuiCol_SeparatorHovered] = imColorDefaultGreen;
    style.Colors[ImGuiCol_SeparatorActive] = imColorDefaultGreen;
    style.Colors[ImGuiCol_ResizeGrip] = imColorDefaultGreen;
    style.Colors[ImGuiCol_ResizeGripHovered] = imColorDefaultGreen;
    style.Colors[ImGuiCol_ResizeGripActive] = imColorDefaultGreen;
    style.Colors[ImGuiCol_Tab] = imColorDefaultGreen;
    style.Colors[ImGuiCol_TabHovered] = imColorHoveredGray;
    style.Colors[ImGuiCol_TabActive] = ImVec4(0.64f, 0.64f, 0.64f, 1.00f);
    style.Colors[ImGuiCol_TabUnfocused] = ImVec4(0.07f, 0.10f, 0.15f, 1.00f);
    style.Colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.14f, 0.26f, 0.42f, 1.00f);
    style.Colors[ImGuiCol_PlotLines] = ImVec4(0.61f, 0.61f, 0.61f, 1.00f);
    style.Colors[ImGuiCol_PlotLinesHovered] = ImVec4(1.00f, 0.43f, 0.35f, 1.00f);
    style.Colors[ImGuiCol_PlotHistogram] = ImVec4(0.90f, 0.70f, 0.00f, 1.00f);
    style.Colors[ImGuiCol_PlotHistogramHovered] = ImVec4(1.00f, 0.60f, 0.00f, 1.00f);
    style.Colors[ImGuiCol_TableHeaderBg] = ImVec4(0.1f, 0.1f, 0.1f, 0.8f);                 // ImGuiCol_FrameBg but bit darker and transparent
    style.Colors[ImGuiCol_TableBorderStrong] = ImVec4(0.31f, 0.31f, 0.35f, 1.00f);
    style.Colors[ImGuiCol_TableBorderLight] = ImVec4(0.23f, 0.23f, 0.25f, 1.00f);
    style.Colors[ImGuiCol_TableRowBg] = ImVec4(0.15f, 0.18f, 0.06f, 0.8f);                 // ImGuiCol_FrameBg but bit darker and transparent
    style.Colors[ImGuiCol_TableRowBgAlt] = ImVec4(0.23f, 0.26f, 0.14f, 0.8f);              // ImGuiCol_FrameBg but transparent a bit
    style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(0.16f, 0.18f, 0.10f, 1.00f);
    style.Colors[ImGuiCol_DragDropTarget] = ImVec4(1.00f, 1.00f, 0.00f, 1.00f);
    style.Colors[ImGuiCol_NavHighlight] = ImVec4(0.26f, 0.59f, 0.98f, 1.00f);
    style.Colors[ImGuiCol_NavWindowingHighlight] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
    style.Colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.80f, 0.80f, 0.80f, 1.00f);
    style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.80f);

    m_pPge->getPure().getUImanager().setGuiDrawCallback(drawDearImGuiCb);
} // initialize()

void proofps_dd::GUI::shutdown()
{
    m_sAvailableMapsListForForceSelectComboBox.clear();

    m_pSlidingProof88Laugh.clear();

    if (m_pObjLoadingScreenBg && m_pObjLoadingScreenLogoImg)
    {
        delete m_pObjLoadingScreenBg;
        delete m_pObjLoadingScreenLogoImg;
        m_pObjLoadingScreenBg = nullptr;
        m_pObjLoadingScreenLogoImg = nullptr;
    }

    if (m_pEventsServer)
    {
        delete m_pEventsServer;
        m_pEventsServer = nullptr;
    }

    if (m_pEventsPlayerAmmoChange)
    {
        delete m_pEventsPlayerAmmoChange;
        m_pEventsPlayerAmmoChange = nullptr;
    }

    if (m_pEventsPlayerApChange)
    {
        delete m_pEventsPlayerApChange;
        m_pEventsPlayerApChange = nullptr;
    }

    if (m_pEventsPlayerFiatMoneyChange)
    {
        delete m_pEventsPlayerFiatMoneyChange;
        m_pEventsPlayerFiatMoneyChange = nullptr;
    }

    if (m_pEventsPlayerHpChange)
    {
        delete m_pEventsPlayerHpChange;
        m_pEventsPlayerHpChange = nullptr;
    }

    if (m_pEventsPlayerInventoryChange)
    {
        delete m_pEventsPlayerInventoryChange;
        m_pEventsPlayerInventoryChange = nullptr;
    }

    if (m_pEventsItemPickup)
    {
        delete m_pEventsItemPickup;
        m_pEventsItemPickup = nullptr;
    }

    if (m_pEventsDeathKill)
    {
        delete m_pEventsDeathKill;
        m_pEventsDeathKill = nullptr;
    }

    if (m_pXHair)
    {
        delete m_pXHair;
        m_pXHair = nullptr;
    }

    if (m_pMinimap)
    {
        delete m_pMinimap;
        m_pMinimap = nullptr;
    }

    cleanInGameBuyMenu();

    // no need to destroy Dear ImGui since its resources are managed by PURE/PGE

    m_pFontMarkdownDefault = nullptr;
    m_pFontMarkdownDefaultBold = nullptr;
    m_pFontMarkdownH1 = nullptr;
    m_pFontMarkdownH2 = nullptr;
    m_pFontMarkdownH3 = nullptr;

    m_pFontMarkdownDefaultScaled = nullptr;
    m_pFontMarkdownDefaultBoldScaled = nullptr;
    m_pFontMarkdownH1Scaled = nullptr;
    m_pFontMarkdownH2Scaled = nullptr;
    m_pFontMarkdownH3Scaled = nullptr;

    m_pImFontFragTableNonScaled = nullptr;
    m_pImFontHudGeneralScaled = nullptr;
    m_pImFontHudSmallerScaled = nullptr;
}

const proofps_dd::GUI::MainMenuState& proofps_dd::GUI::getMainMenuState() const
{
    return m_currentMenuInMainMenu;
}

void proofps_dd::GUI::setServerSoftRestartGameCallback(ServerRestartGameCallback cb)
{
    m_cbServerSoftRestartGame = std::move(cb);
}

void proofps_dd::GUI::setServerHardRestartGameCallback(ServerRestartGameCallback cb)
{
    m_cbServerHardRestartGame = std::move(cb);
}

const proofps_dd::GUI::InGameMenuState& proofps_dd::GUI::getInGameMenuState() const
{
    return m_currentMenuInInGameMenu;
}

void proofps_dd::GUI::hideInGameMenu()
{
    m_currentMenuInInGameMenu = InGameMenuState::None;
    cleanInGameBuyMenu();
}

/**
* @return True if toggle results in showing the menu, false otherwise.
*/
bool proofps_dd::GUI::showHideInGameTeamSelectMenu()
{
    // reason of these complicated conditions is explained in showHideInGameServerAdminMenu()
    if (m_currentMenuInInGameMenu == InGameMenuState::None)
    {
        m_currentMenuInInGameMenu = InGameMenuState::Welcome_TeamSelect_Spectator;
        return true;
    }

    if (m_currentMenuInInGameMenu == InGameMenuState::Welcome_TeamSelect_Spectator)
    {
        m_currentMenuInInGameMenu = InGameMenuState::None;
    }
    return false;
}

void proofps_dd::GUI::showInGameTeamSelectMenu()
{
    m_currentMenuInInGameMenu = InGameMenuState::Welcome_TeamSelect_Spectator;
}

/**
* @return True if toggle results in showing the menu, false otherwise.
*/
bool proofps_dd::GUI::showHideInGameBuyMenu()
{
    // reason of these complicated conditions is explained in showHideInGameServerAdminMenu()
    if (m_currentMenuInInGameMenu == InGameMenuState::None)
    {
        m_currentMenuInInGameMenu = InGameMenuState::Buy;
        m_buyMenuPageCurrent = BuyMenuPage::Buy;
        return true;
    }
    
    if (m_currentMenuInInGameMenu == InGameMenuState::Buy)
    {
        m_currentMenuInInGameMenu = InGameMenuState::None;
        m_buyMenuPageCurrent = BuyMenuPage::None;
        cleanInGameBuyMenu(); // must-have to avoid stale ptrs after map change or disconnect-reconnect
    }
    return false;
}

/**
* @return True if toggle results in showing the menu, false otherwise.
*         False means the menu was already shown, so we either moved to next page or closed the menu.
*/
bool proofps_dd::GUI::showAndLoopBuyMenuPages()
{
    if (m_currentMenuInInGameMenu == InGameMenuState::None)
    {
        return showHideInGameBuyMenu();
    }

    // obviously I'm assuming BuyMenuPage is contiguous
    m_buyMenuPageCurrent = static_cast<BuyMenuPage>(static_cast<int>(m_buyMenuPageCurrent) + 1);

    if (m_buyMenuPageCurrent == BuyMenuPage::COUNT)
    {
        return showHideInGameBuyMenu();
    }

    return false;
}

void proofps_dd::GUI::showMandatoryGameModeConfigMenu()
{
    showInGameTeamSelectMenu();
}

void proofps_dd::GUI::showMandatoryGameModeConfigMenuOnlyIfGameModeIsNotYetConfiguredForCurrentPlayer()
{
    assert(GameMode::getGameMode());

    assert(m_pMapPlayers);
    const auto it = m_pMapPlayers->find(m_pNetworking->getMyServerSideConnectionHandle());
    if (it != m_pMapPlayers->end())
    {
        if (!GameMode::getGameMode()->isPlayerAllowedForGameplay(it->second))
        {
            showInGameTeamSelectMenu();
        }
    }
}

/**
* @return True if toggle results in showing the menu, false otherwise.
*/
bool proofps_dd::GUI::showHideInGameServerAdminMenu()
{
    // these complicated conditions are needed because it CAN happen that when this function
    // is invoked from the Server Admin menu, current m_currentMenuInInGameMenu has been already
    // changed to something else e.g. Team Selection menu due to Game Restart action selected
    // (can happen if the current server player still not yet selected any team), in such case
    // we should not set it to None here.
    // And as a rule of thumb, we do not toggle in-game menus from each other.
    if (m_currentMenuInInGameMenu == InGameMenuState::None)
    {
        m_currentMenuInInGameMenu = InGameMenuState::ServerAdmin;
        return true;
    }

    if (m_currentMenuInInGameMenu == InGameMenuState::ServerAdmin)
    {
        m_currentMenuInInGameMenu = InGameMenuState::None;
    }
    return false;
}

void proofps_dd::GUI::resetMenuStates(bool bExitingFromGameSession)
{
    m_currentMenuInInGameMenu = InGameMenuState::None;
    m_buyMenuPageCurrent = BuyMenuPage::None;
    m_gameInfoPageCurrent = GameInfoPage::None;

    if (bExitingFromGameSession)
    {
        showBgWithLogo();
        if (m_pPge->getConfigProfiles().getVars()[CVAR_GUI_MAINMENU].getAsBool())
        {
            m_currentMenuInMainMenu = MainMenuState::Main;
        }
        else
        {
            m_currentMenuInMainMenu = MainMenuState::Exiting;
            m_pPge->getPure().getWindow().Close();
        }
    }
    else
    {
        if (m_pPge->getConfigProfiles().getVars()[CVAR_GUI_MAINMENU].getAsBool())
        {
            m_currentMenuInMainMenu = MainMenuState::Main;
            showBgWithLogo();
        }
        else
        {
            m_currentMenuInMainMenu = MainMenuState::None;
            hideBgWithLogo();
        }
    }
}

void proofps_dd::GUI::showLoadingScreen(int nProgress, const std::string& sMapFilename)
{
    if ( showBgWithLogo() )
    {
        textForNextFrame(
            "Let me think a bit about " + sMapFilename + " ... " + std::to_string(nProgress) + " %",
            200,
            m_pPge->getPure().getWindow().getClientHeight() / 2 +
            static_cast<int>(m_pObjLoadingScreenLogoImg->getPosVec().getY() -
                m_pObjLoadingScreenLogoImg->getSizeVec().getY() / 2.f));
        m_pPge->getPure().getRenderer()->RenderScene();
    }
}

void proofps_dd::GUI::hideLoadingScreen()
{
    hideBgWithLogo();
}

bool proofps_dd::GUI::isLoadingScreenVisible()
{
    if (m_pObjLoadingScreenBg && m_pObjLoadingScreenLogoImg)
    {
        return (m_pObjLoadingScreenBg->isRenderingAllowed() && m_pObjLoadingScreenLogoImg->isRenderingAllowed());
    }
    return false;
}

bool proofps_dd::GUI::showBgWithLogo()
{
    if (m_pObjLoadingScreenBg && m_pObjLoadingScreenLogoImg)
    {
        m_pObjLoadingScreenBg->Show();
        m_pObjLoadingScreenLogoImg->Show();
        return true;
    }
    return false;
}

bool proofps_dd::GUI::hideBgWithLogo()
{
    if (m_pObjLoadingScreenBg && m_pObjLoadingScreenLogoImg)
    {
        m_pObjLoadingScreenBg->Hide();
        m_pObjLoadingScreenLogoImg->Hide();
        return true;
    }
    return false;
}

proofps_dd::XHair* proofps_dd::GUI::getXHair()
{
    return m_pXHair;
}

proofps_dd::Minimap* proofps_dd::GUI::getMinimap()
{
    return m_pMinimap;
}

proofps_dd::DeathKillEventLister* proofps_dd::GUI::getDeathKillEvents()
{
    return m_pEventsDeathKill;
}

proofps_dd::EventLister<>* proofps_dd::GUI::getItemPickupEvents()
{
    return m_pEventsItemPickup;
}

proofps_dd::EventLister<>* proofps_dd::GUI::getPlayerInventoryChangeEvents()
{
    return m_pEventsPlayerInventoryChange;
}

proofps_dd::EventLister<>* proofps_dd::GUI::getPlayerHpChangeEvents()
{
    return m_pEventsPlayerHpChange;
}

proofps_dd::EventLister<>* proofps_dd::GUI::getPlayerApChangeEvents()
{
    return m_pEventsPlayerApChange;
}

proofps_dd::EventLister<>* proofps_dd::GUI::getPlayerFiatMoneyChangeEvents()
{
    return m_pEventsPlayerFiatMoneyChange;
}

proofps_dd::EventLister<>* proofps_dd::GUI::getPlayerAmmoChangeEvents()
{
    return m_pEventsPlayerAmmoChange;
}

proofps_dd::ServerEventLister* proofps_dd::GUI::getServerEvents()
{
    return m_pEventsServer;
}

void proofps_dd::GUI::showGameObjectives()
{
    m_gameInfoPageCurrent = GameInfoPage::FragTable;
}

void proofps_dd::GUI::hideGameObjectives()
{
    m_gameInfoPageCurrent = GameInfoPage::None;
}

void proofps_dd::GUI::showAndLoopGameInfoPages()
{
    // obviously I'm assuming GameInfoPage is contiguous
    m_gameInfoPageCurrent = static_cast<GameInfoPage>(static_cast<int>(m_gameInfoPageCurrent) + 1);

    if (!m_pNetworking->isServer())
    {
        // client cannot show all pages
        if (m_gameInfoPageCurrent == GameInfoPage::AllPlayersDebugDataServer)
        {
            m_gameInfoPageCurrent = static_cast<GameInfoPage>(static_cast<int>(m_gameInfoPageCurrent) + 1);
        }
    }

    if (m_gameInfoPageCurrent == GameInfoPage::COUNT)
    {
        m_gameInfoPageCurrent = GameInfoPage::None;
    }
}

void proofps_dd::GUI::textForNextFrame(const std::string& s, int nPureX, int nPureY)
{
    m_pPge->getPure().getUImanager().textTemporalLegacy(s, nPureX, nPureY)->SetDropShadow(true);
}

void proofps_dd::GUI::textPermanent(const std::string& s, int nPureX, int nPureY)
{
    m_pPge->getPure().getUImanager().textPermanentLegacy(s, nPureX, nPureY)->SetDropShadow(true);
}

void proofps_dd::GUI::showCountdownTimerForRespawnOrForcedSpectating(
    const Player* const pKillerPlayer)
{
    assert(GameMode::getGameMode());
    if (GameMode::getGameMode()->isGameWon())
    {
        return;
    }

    assert(m_pMapPlayers);
    m_timePlayerDied = std::chrono::steady_clock::now();
    m_bShowCountdownTimerForRespawnOrForcedSpectating = true;

    m_sExtraText_CountdownTimerForRespawnOrForcedSpectating.clear();
    m_sExtraText_2_CountdownTimerForRespawnOrForcedSpectating.clear();
    if (pKillerPlayer)
    {
        m_colorExtraText_CountdownTimerForRespawnOrForcedSpectating = GUI::getImVec4fromPureColor( TeamDeathMatchMode::getTeamColor(pKillerPlayer->getTeamId()) );
        m_sExtraText_CountdownTimerForRespawnOrForcedSpectating = pKillerPlayer->getName() + " killed you having";
        m_sExtraText_2_CountdownTimerForRespawnOrForcedSpectating =
            std::to_string(pKillerPlayer->getHealth().getNew()) + "% HP and " +
            std::to_string(pKillerPlayer->getArmor().getNew()) + "% AP remaining.";
    }
    else
    {
        m_colorExtraText_CountdownTimerForRespawnOrForcedSpectating = {1.f, 1.f, 1.f, 1.f};
    }
}

void proofps_dd::GUI::hideCountdownTimerForRespawnOrForcedSpectating()
{
    m_bShowCountdownTimerForRespawnOrForcedSpectating = false;
    m_sExtraText_CountdownTimerForRespawnOrForcedSpectating.clear();
    m_sExtraText_2_CountdownTimerForRespawnOrForcedSpectating.clear();
}

bool proofps_dd::GUI::isVisible_CountdownTimerForRespawnOrForcedSpectating() const
{
    return m_bShowCountdownTimerForRespawnOrForcedSpectating;
}

void proofps_dd::GUI::fastForwardCountdownTimerForRespawnOrForcedSpectating(std::chrono::milliseconds::rep byMillisecs)
{
    if (!m_bShowCountdownTimerForRespawnOrForcedSpectating)
    {
        return;
    }

    if ( (std::chrono::duration_cast<std::chrono::milliseconds>(m_timePlayerDied.time_since_epoch())).count() < byMillisecs)
    {
        // shall not happen but who knows ...
        return;
    }

    m_timePlayerDied -= std::chrono::milliseconds(byMillisecs);
}

void proofps_dd::GUI::updateNonDearImGuiElements()
{
    m_pSlidingProof88Laugh.update(m_pPge->getAudio());
}

proofps_dd::PureObject3dInOutSlider& proofps_dd::GUI::getSlidingProof88Laugh()
{
    return m_pSlidingProof88Laugh;
}

bool proofps_dd::GUI::sendWeaponBuyRequestToServer(
    const proofps_dd::Player& player,
    const Weapon& wpn)
{
    try
    {
        const auto eMapItemType = player.getMapItemTypeByWeaponInstance(wpn);
        return processBuyMenuBuyPageSelectedItemType(static_cast<int>(eMapItemType), player);
    }
    catch (const std::exception& /*e*/)
    {
        // knife is not map item thus it can also throw
        //getConsole().EOLn("%s: ERROR: getMapItemTypeByWeaponInstance() threw for wpn %s: %s!", __func__, wpn.getName(), e.what());
    }
    return false;
}


// ############################## PROTECTED ##############################


// ############################### PRIVATE ###############################


PGE* proofps_dd::GUI::m_pPge = nullptr;
proofps_dd::CameraHandling* proofps_dd::GUI::m_pCamera = nullptr;
proofps_dd::Config* proofps_dd::GUI::m_pConfig = nullptr;
proofps_dd::Maps* proofps_dd::GUI::m_pMaps = nullptr;
proofps_dd::Networking* proofps_dd::GUI::m_pNetworking = nullptr;
std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>* proofps_dd::GUI::m_pMapPlayers = nullptr;
proofps_dd::PlayerHandling* proofps_dd::GUI::m_pPlayerHandling = nullptr;
const PgeObjectPool<proofps_dd::Smoke>* proofps_dd::GUI::m_pSmokes = nullptr;
proofps_dd::Sounds* proofps_dd::GUI::m_pSounds = nullptr;

proofps_dd::GUI::ServerRestartGameCallback proofps_dd::GUI::m_cbServerSoftRestartGame{};
proofps_dd::GUI::ServerRestartGameCallback proofps_dd::GUI::m_cbServerHardRestartGame{};

proofps_dd::GUI::MainMenuState proofps_dd::GUI::m_currentMenuInMainMenu = proofps_dd::GUI::MainMenuState::Main;

bool proofps_dd::GUI::m_bShowCountdownTimerForRespawnOrForcedSpectating = false;
std::chrono::time_point<std::chrono::steady_clock> proofps_dd::GUI::m_timePlayerDied{};
std::string proofps_dd::GUI::m_sExtraText_CountdownTimerForRespawnOrForcedSpectating;
std::string proofps_dd::GUI::m_sExtraText_2_CountdownTimerForRespawnOrForcedSpectating;
ImVec4 proofps_dd::GUI::m_colorExtraText_CountdownTimerForRespawnOrForcedSpectating;

bool proofps_dd::GUI::m_bShowHealthAndArmor = false;

proofps_dd::GUI::InGameMenuState proofps_dd::GUI::m_currentMenuInInGameMenu = proofps_dd::GUI::InGameMenuState::None;
std::vector<proofps_dd::GUI::BuyMenuEntry> proofps_dd::GUI::m_vecBuyMenuEntries{};
const Weapon* proofps_dd::GUI::m_wpnShowDetail = nullptr;
proofps_dd::MapItemType proofps_dd::GUI::m_mapItemTypeShowDetail = proofps_dd::MapItemType::ITEM_HEALTH;
proofps_dd::GUI::BuyMenuPage proofps_dd::GUI::m_buyMenuPageCurrent = proofps_dd::GUI::BuyMenuPage::None;
std::string proofps_dd::GUI::m_playersListForMoneySendComboBox;
int proofps_dd::GUI::m_iSelectedItemPlayersListForMoneySendComboBox = -1;
int proofps_dd::GUI::m_nAmountForMoneySend = 0;
std::string proofps_dd::GUI::m_playersListForBountyPutComboBox;
int proofps_dd::GUI::m_iSelectedItemPlayersListForBountyPutComboBox = -1;
int proofps_dd::GUI::m_nAmountForPutBounty = 0;

proofps_dd::XHair* proofps_dd::GUI::m_pXHair = nullptr;
proofps_dd::Minimap* proofps_dd::GUI::m_pMinimap = nullptr;
proofps_dd::DeathKillEventLister* proofps_dd::GUI::m_pEventsDeathKill = nullptr;
proofps_dd::EventLister<>* proofps_dd::GUI::m_pEventsItemPickup = nullptr;
proofps_dd::EventLister<>* proofps_dd::GUI::m_pEventsPlayerInventoryChange = nullptr;
proofps_dd::EventLister<>* proofps_dd::GUI::m_pEventsPlayerHpChange = nullptr;
proofps_dd::EventLister<>* proofps_dd::GUI::m_pEventsPlayerApChange = nullptr;
proofps_dd::EventLister<>* proofps_dd::GUI::m_pEventsPlayerFiatMoneyChange = nullptr;
proofps_dd::EventLister<>* proofps_dd::GUI::m_pEventsPlayerAmmoChange = nullptr;
proofps_dd::ServerEventLister* proofps_dd::GUI::m_pEventsServer = nullptr;
PureObject3D* proofps_dd::GUI::m_pObjLoadingScreenBg = nullptr;
PureObject3D* proofps_dd::GUI::m_pObjLoadingScreenLogoImg = nullptr;
std::string proofps_dd::GUI::m_sAvailableMapsListForForceSelectComboBox;
proofps_dd::PureObject3dInOutSlider proofps_dd::GUI::m_pSlidingProof88Laugh;

ImFont* proofps_dd::GUI::m_pImFontFragTableNonScaled = nullptr;
ImFont* proofps_dd::GUI::m_pImFontHudGeneralScaled = nullptr;
ImFont* proofps_dd::GUI::m_pImFontHudSmallerScaled = nullptr;
float proofps_dd::GUI::m_fScalingFactor = 1.f; /* after init, should be adjusted based on display resolution */
float proofps_dd::GUI::m_fFontSizePxHudGeneralScaled = fDefaultFontSizePixels; /* after init, should be adjusted based on display resolution */
float proofps_dd::GUI::m_fFontSizePxHudSmallerScaled = fDefaultFontSizePixels - 4; /* after init, should be adjusted based on display resolution */
float proofps_dd::GUI::fEmbeddedDefaultFontSizePixelsScaled = fEmbeddedDefaultFontSizePixels; /* after init, should be adjusted based on display resolution */

float proofps_dd::GUI::m_fFontSizePxMarkdownH3Scaled = fDefaultFontSizeMarkdownH3Pixels; /* after init, should be adjusted based on display resolution */
float proofps_dd::GUI::m_fFontSizePxMarkdownDefaultScaled = fDefaultFontSizeMarkdownPixels; /* after init, should be adjusted based on display resolution */
ImGui::MarkdownConfig proofps_dd::GUI::m_mdConfig{};
ImFont* proofps_dd::GUI::m_pFontMarkdownDefault = nullptr;
ImFont* proofps_dd::GUI::m_pFontMarkdownDefaultBold = nullptr;
ImFont* proofps_dd::GUI::m_pFontMarkdownH1 = nullptr;
ImFont* proofps_dd::GUI::m_pFontMarkdownH2 = nullptr;
ImFont* proofps_dd::GUI::m_pFontMarkdownH3 = nullptr;
ImFont* proofps_dd::GUI::m_pFontMarkdownDefaultScaled = nullptr;
ImFont* proofps_dd::GUI::m_pFontMarkdownDefaultBoldScaled = nullptr;
ImFont* proofps_dd::GUI::m_pFontMarkdownH1Scaled = nullptr;
ImFont* proofps_dd::GUI::m_pFontMarkdownH2Scaled = nullptr;
ImFont* proofps_dd::GUI::m_pFontMarkdownH3Scaled = nullptr;

proofps_dd::GUI::GameInfoPage proofps_dd::GUI::m_gameInfoPageCurrent = proofps_dd::GUI::GameInfoPage::None;

void proofps_dd::GUI::addHintToItem(const char* szHint)
{
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("%s", szHint);
    }
    ImGui::SameLine();
}

void proofps_dd::GUI::addHintToItem(const float& fImGuiX, const float& fImGuiY, const char* szHint)
{
    ImGui::SetCursorPos(ImVec2(fImGuiX, fImGuiY));
    addHintToItem(szHint);
}

void proofps_dd::GUI::addHintToItemByCVar(std::string& sHint, const PGEcfgVariable& cvar)
{
    // 1st technique: this will add tooltip to the GUI control itself; invoke it after you draw the specific control!
    //if (ImGui::IsItemHovered())
    //{
    //    if (sHint.empty())
    //    {
    //        sHint += cvar.getShortHint() + '\n' + '\n';
    //        for (const auto& sLongHintLine : cvar.getLongHint())
    //        {
    //            sHint += sLongHintLine + '\n';
    //        }
    //    }
    //    ImGui::SetTooltip("%s", sHint.c_str());
    //}

    // 2nd technique: this will add a grey (?) in front of the GUI control
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered())
    {
        if (sHint.empty())
        {
            sHint = cvar.getShortHint() + '\n';
            if (!cvar.getLongHint().empty())
            {
                sHint += + '\n';
            }
            for (const auto& sLongHintLine : cvar.getLongHint())
            {
                sHint += sLongHintLine + '\n';
            }
        }
        ImGui::SetTooltip("%s", sHint.c_str());
    }
    ImGui::SameLine();
}

float proofps_dd::GUI::calcContentStartY(const float& fContentHeight, const float& fRemainingSpaceY)
{
    const auto& fRenderAreaHeight = m_pPge->getPure().getCamera().getViewport().size.height;
    return (fRenderAreaHeight / 2 < (fRenderAreaHeight - fRemainingSpaceY)) ?
        0 : ((fContentHeight >= fRemainingSpaceY) ?
             0 : (fRenderAreaHeight / 2 - fContentHeight / 2) - (fRenderAreaHeight- fRemainingSpaceY));
}

void proofps_dd::GUI::drawMainMenu(const float& fRemainingSpaceY)
{
    struct MenuButton
    {
        const char* zstr;
        MainMenuState menuState;
    };
    constexpr auto menuButtons = PFL::std_array_of<MenuButton>(
        MenuButton{ "C R E A T E  G A M E", MainMenuState::CreateGame },
        MenuButton{ "J O I N  G A M E", MainMenuState::JoinGame },
        MenuButton{ "S E T T I N G S", MainMenuState::Settings },
        MenuButton{ "M A P  E D I T O R", MainMenuState::MapEditor },
        MenuButton{ "A B O U T", MainMenuState::About },
        MenuButton{ "E X I T", MainMenuState::Exiting });

    constexpr float fBtnWidth = 150.f;
    constexpr float fBtnHeight = 20.f;
    constexpr float fBtnSpacingY = 30.f;
    // fContentHeight is now calculated manually, in future it should be calculated somehow automatically by pre-defining abstract elements
    constexpr float fContentHeight = menuButtons.size() * (fBtnHeight + fBtnSpacingY) + fBtnSpacingY + fDefaultFontSizePixels * 2 /* 2 lines for versions texts under buttons */;
    const float fContentStartY = calcContentStartY(fContentHeight, fRemainingSpaceY) + 50 /* avoid starting too close to logo */;

    // trying to generalize previously hardcoded way of buttons draw
    for (size_t i = 0; i < menuButtons.size(); i++)
    {
        ImGui::SetCursorPos(ImVec2(ImGui::GetWindowSize().x / 2 - fBtnWidth / 2, fContentStartY + (fBtnSpacingY * i)));
        // in case of buttons, remove size argument (ImVec2) to auto-resize
        if (ImGui::Button(menuButtons[i].zstr, ImVec2(fBtnWidth, fBtnHeight)))
        {
            m_currentMenuInMainMenu = menuButtons[i].menuState;
        }
    }

    constexpr char* const szMapEditorUrl = "https://gitlab.com/bodnartibi/proofps-dd-map-editor";
    // not nice, shall be callback but this is just a quick way of implementing stuff ...
    if (m_currentMenuInMainMenu == MainMenuState::CreateGame)
    {
        PGEcfgVariable& cvarSvGamemode = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvGamemode];
        // re-create game mode instance, to make sure all GUI elements are rendeder properly for the game mode
        // even if we don't click on the game mode in drawCreateGameMenu()
        GameMode::createGameMode(static_cast<GameModeType>(cvarSvGamemode.getAsInt()), *m_pMapPlayers);
    }
    else if (m_currentMenuInMainMenu == MainMenuState::Exiting)
    {
        m_pPge->getPure().getWindow().Close();
    }
    else if (m_currentMenuInMainMenu == MainMenuState::MapEditor)
    {
        m_currentMenuInMainMenu = MainMenuState::Main; // reset immediately
        browseToUrl(szMapEditorUrl, true /* ask for confirmation */);
    }
    browseOpenDialogHandler(szMapEditorUrl);

    const std::string sVersion = std::string("v") + proofps_dd::GAME_VERSION;
    ImGui::SetCursorPosX(getDearImGui2DposXforWindowCenteredText(sVersion));
    ImGui::SetCursorPosY(fContentStartY + (fBtnSpacingY * menuButtons.size()));
    ImGui::TextUnformatted(sVersion.c_str());

    const std::string sLatestAlpVersion = std::string("(Latest ALP is v") + proofps_dd::GAME_VERSION_LATEST_ALP + ")";
    ImGui::SetCursorPosX(getDearImGui2DposXforWindowCenteredText(sLatestAlpVersion));
    ImGui::TextDisabled("%s", sLatestAlpVersion.c_str());
}

float proofps_dd::GUI::drawPlayerNameInputBox()
{
    PGEcfgVariable& cvarClName = m_pPge->getConfigProfiles().getVars()[Player::szCVarClName];
    ImGui::AlignTextToFramePadding();
    static std::string sHintClName; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintClName, cvarClName);
    ImGui::TextUnformatted("Player Name:");
    ImGui::SameLine();
    const auto fInputBoxPosX = ImGui::GetCursorPosX();
    
    ImGui::PushItemWidth(200);

    static char szPlayerName[MsgUserNameChangeAndBootupDone::nUserNameBufferLength];
    strncpy_s(
        szPlayerName,
        MsgUserNameChangeAndBootupDone::nUserNameBufferLength,
        cvarClName.getAsString().c_str(),
        cvarClName.getAsString().length());
    if (ImGui::InputText("##inputPlayerName", szPlayerName, IM_ARRAYSIZE(szPlayerName)))
    {
        cvarClName.Set(szPlayerName);
    }

    ImGui::PopItemWidth();

    return fInputBoxPosX;
}

void proofps_dd::GUI::drawCreateGameServerMapSelection()
{
    assert(m_pMaps);

    ImGui::TextUnformatted("[ Map Configuration ]");

    ImGui::Indent();
    {
        const auto fBasePosX = ImGui::GetCursorPosX();

        constexpr float fMapMoveBtnsWidth = 30;
        constexpr float fMapMoveBtnsHeight = 19;
        constexpr float fMapMoveBtnsVerticalDistanceFromListBoxes = 10;
        constexpr float fMapMoveBtnsVerticalDistanceFromEachOther = fMapMoveBtnsHeight + 1;
        constexpr float fMapListboxesWidth = 150;
        constexpr int nMapListboxesHeightAsItemCount = 4;
        const float fMapMoveBtnsPosX = fBasePosX + fMapListboxesWidth + fMapMoveBtnsVerticalDistanceFromListBoxes;
        const float fMapsAvailListBoxX = fMapMoveBtnsPosX + fMapMoveBtnsWidth + fMapMoveBtnsVerticalDistanceFromListBoxes;

        ImGui::TextUnformatted("Mapcycle:");

        ImGui::SameLine(fMapsAvailListBoxX);
        ImGui::TextUnformatted("Available Maps:");

        const auto fBasePosY = ImGui::GetCursorPosY();

        // first I draw the 2 listboxes, and only after them I draw the move btns in between them
        ImGui::PushItemWidth(fMapListboxesWidth);
        static int iActiveItemMapcycle = 0;
        ImGui::PushID("listBoxMapcycle"); // TODO: this I also put here as workaround for the BeginDragDropSource() assertion failure (but didnt work)
        ImGui::ListBox(
            "##listBoxMapcycle",
            &iActiveItemMapcycle,
            m_pMaps->getMapcycle().mapcycleGetAsCharPtrArray(),
            static_cast<int>(m_pMaps->getMapcycle().mapcycleGet().size()),
            nMapListboxesHeightAsItemCount);

        // start dragging from mapcycle to available maps
        if ((iActiveItemMapcycle >= 0) && (iActiveItemMapcycle < static_cast<int>(m_pMaps->getMapcycle().mapcycleGet().size())))
        {
            // TODO: I believe I should NOT use ImGuiDragDropFlags_SourceAllowNullID here, but I'm using it as workaround,
            // because without it assertion fails in BeginDragDropSource() about id being 0, even though all my controls
            // here have proper ID. We should try leaving the flag when we update Dear ImGUI.
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID/*ImGuiDragDropFlags_None*/))
            {
                // Set payload to carry the index of our item (could be anything)
                ImGui::SetDragDropPayload("dnd_listBoxMapcycle", &iActiveItemMapcycle, sizeof(int));

                // Display preview (could be anything, e.g. when dragging an image we could decide to display
                // the filename and a small preview of the image, etc.)
                ImGui::Text("Move: %s", m_pMaps->getMapcycle().mapcycleGetAsCharPtrArray()[iActiveItemMapcycle]);
                ImGui::EndDragDropSource();
            }
        }

        // end dragging from available maps to mapcycle
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("dnd_listBoxAvailMaps"))
            {
                IM_ASSERT(payload->DataSize == sizeof(int));
                int payload_n = *(const int*)payload->Data;
                m_pMaps->getMapcycle().mapcycleAdd_availableMapsRemove(m_pMaps->getMapcycle().availableMapsGetElem(payload_n));
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::PopID();

        ImGui::SameLine(fMapsAvailListBoxX);
        static int iActiveItemMapsAvailable = 0;
        ImGui::PushID("listBoxAvailMaps"); // TODO: this I also put here as workaround for the BeginDragDropSource() assertion failure (but didnt work)
        ImGui::ListBox(
            "##listBoxAvailMaps",
            &iActiveItemMapsAvailable,
            m_pMaps->getMapcycle().availableMapsGetAsCharPtrArray(),
            static_cast<int>(m_pMaps->getMapcycle().availableMapsGet().size()),
            nMapListboxesHeightAsItemCount);

        // start dragging from available maps to mapcycle
        if ((iActiveItemMapsAvailable >= 0) && (iActiveItemMapsAvailable < static_cast<int>(m_pMaps->getMapcycle().availableMapsGet().size())))
        {
            // TODO: I believe I should NOT use ImGuiDragDropFlags_SourceAllowNullID here, but I'm using it as workaround,
            // because without it assertion fails in BeginDragDropSource() about id being 0, even though all my controls
            // here have proper ID. We should try leaving the flag when we update Dear ImGUI.
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID/*ImGuiDragDropFlags_None*/))
            {
                // Set payload to carry the index of our item (could be anything)
                ImGui::SetDragDropPayload("dnd_listBoxAvailMaps", &iActiveItemMapsAvailable, sizeof(int));

                // Display preview (could be anything, e.g. when dragging an image we could decide to display
                // the filename and a small preview of the image, etc.)
                ImGui::Text("Move: %s", m_pMaps->getMapcycle().availableMapsGetAsCharPtrArray()[iActiveItemMapsAvailable]);
                ImGui::EndDragDropSource();
            }
        }

        // end dragging from mapcycle to available maps
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("dnd_listBoxMapcycle"))
            {
                IM_ASSERT(payload->DataSize == sizeof(int));
                int payload_n = *(const int*)payload->Data;
                m_pMaps->getMapcycle().mapcycleRemove_availableMapsAdd(m_pMaps->getMapcycle().mapcycleGet()[payload_n]);
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::PopID();

        ImGui::PopItemWidth();

        ImGui::SetCursorPos(ImVec2(fMapMoveBtnsPosX, fBasePosY));
        if (ImGui::Button("<", ImVec2(fMapMoveBtnsWidth, fMapMoveBtnsHeight)))
        {
            // not sure if it can be -1 but check always anyway!
            if ((iActiveItemMapsAvailable >= 0) && (iActiveItemMapsAvailable < static_cast<int>(m_pMaps->getMapcycle().availableMapsGet().size())))
            {
                // Maps ensures availableMapsGetAsCharPtrArray() and availableMapsGet() have always same number of elements!
                m_pMaps->getMapcycle().mapcycleAdd_availableMapsRemove(m_pMaps->getMapcycle().availableMapsGetElem(iActiveItemMapsAvailable));
                if (iActiveItemMapsAvailable >= static_cast<int>(m_pMaps->getMapcycle().availableMapsGet().size()))
                {
                    // if we dont do this, we might need to click inside the listbox again to have valid active item
                    iActiveItemMapsAvailable--;
                }
            }
            //else
            //{
            //    getConsole().EOLn("ERROR: iActiveItemMapsAvailable invalid index: %d!", iActiveItemMapsAvailable);
            //}
        }

        ImGui::SetCursorPos(ImVec2(fMapMoveBtnsPosX, fBasePosY + fMapMoveBtnsVerticalDistanceFromEachOther));
        if (ImGui::Button("<<", ImVec2(fMapMoveBtnsWidth, fMapMoveBtnsHeight)))
        {
            m_pMaps->getMapcycle().mapcycleAdd_availableMapsRemove();
        }

        ImGui::SetCursorPos(ImVec2(fMapMoveBtnsPosX, fBasePosY + fMapMoveBtnsVerticalDistanceFromEachOther * 2));
        if (ImGui::Button(">", ImVec2(fMapMoveBtnsWidth, fMapMoveBtnsHeight)))
        {
            // not sure if it can be -1 but check always anyway!
            if ((iActiveItemMapcycle >= 0) && (iActiveItemMapcycle < static_cast<int>(m_pMaps->getMapcycle().mapcycleGet().size())))
            {
                // Maps ensures availableMapsGetAsCharPtrArray() and availableMapsGet() have always same number of elements!
                m_pMaps->getMapcycle().mapcycleRemove_availableMapsAdd(m_pMaps->getMapcycle().mapcycleGet()[iActiveItemMapcycle]);
                if (iActiveItemMapcycle >= static_cast<int>(m_pMaps->getMapcycle().mapcycleGet().size()))
                {
                    // if we dont do this, we might need to click inside the listbox again to have valid active item
                    iActiveItemMapcycle--;
                }
            }
            //else
            //{
            //    getConsole().EOLn("ERROR: iActiveItemMapcycle invalid index: %d!", iActiveItemMapcycle);
            //}
        }

        ImGui::SetCursorPos(ImVec2(fMapMoveBtnsPosX, fBasePosY + fMapMoveBtnsVerticalDistanceFromEachOther * 3));
        if (ImGui::Button(">>", ImVec2(fMapMoveBtnsWidth, fMapMoveBtnsHeight)))
        {
            m_pMaps->getMapcycle().mapcycleRemove_availableMapsAdd();
        }

        PGEcfgVariable& cvarSvMap = m_pPge->getConfigProfiles().getVars()[proofps_dd::Maps::szCVarSvMap];

        ImGui::AlignTextToFramePadding();
        static std::string sHintSvMap; // static so it is built up by addHintToItemByCVar() only once
        addHintToItemByCVar(sHintSvMap, cvarSvMap);
        ImGui::TextUnformatted("Force-Start on Map:");

        ImGui::SameLine();
        ImGui::PushItemWidth(150);
        static int iSelectMapStart = -1;
        if (iSelectMapStart == -1)
        {
            // initialize current item of comboForceMapStart to what is already set in the CVAR
            iSelectMapStart = 0;
            if (!cvarSvMap.getAsString().empty() && (cvarSvMap.getAsString() != " "))
            {
                int i = 0;
                for (const auto& sTmp : m_pMaps->getMapcycle().availableMapsNoChangingGet())
                {
                    if (sTmp == cvarSvMap.getAsString())
                    {
                        iSelectMapStart = i + 1; // +1 because iSelectMapStart 0 represents first " " elem in m_sAvailableMapsListForForceSelectComboBox
                        break;
                    }
                    i++;
                }
            }
        }

        if (ImGui::Combo( /* this is the items_separated_by_zeros version where we don't specify item count */
            "##comboForceMapStart",
            &iSelectMapStart,
            m_sAvailableMapsListForForceSelectComboBox.c_str()))
        {
            if (iSelectMapStart == 0)
            {
                cvarSvMap.Set("");
            }
            else if (iSelectMapStart <= static_cast<int>(m_pMaps->getMapcycle().availableMapsNoChangingGet().size()))
            {
                /* first empty item as index 0 is NOT in availableMapsNoChangingGet(), that is why index can be == size() */
                cvarSvMap.Set(m_pMaps->getMapcycle().availableMapsNoChangingGetElem(iSelectMapStart - 1));
            }
            else
            {
                getConsole().EOLn("ERROR: comboForceMapStart invalid index: %d!", iSelectMapStart);
            }
        }
        ImGui::PopItemWidth();

        if (GameMode::getGameMode()->isRoundBased() &&
            m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvRgmFinance].getAsBool())
        {
            PGEcfgVariable& cvarSvMapPickupableItemsPresent = m_pPge->getConfigProfiles().getVars()[proofps_dd::Maps::szCVarSvMapPickupableItemsPresent];
            ImGui::AlignTextToFramePadding();
            static std::string sHintSvMapPickupableItemsPresent; // static so it is built up by addHintToItemByCVar() only once
            addHintToItemByCVar(sHintSvMapPickupableItemsPresent, cvarSvMapPickupableItemsPresent);
            ImGui::TextUnformatted("Pickupable Items Present:");
            ImGui::SameLine();
            bool bSvMapPickupableItemsPresent = cvarSvMapPickupableItemsPresent.getAsBool();
            if (ImGui::Checkbox("##cbPickupableItemsPresent", &bSvMapPickupableItemsPresent))
            {
                cvarSvMapPickupableItemsPresent.Set(bSvMapPickupableItemsPresent);
            }
        }

    } // end Map Config
    ImGui::Unindent();
} // drawCreateGameServerMapSelection()

void proofps_dd::GUI::drawTabCreateGameServerSettings()
{
    ImGui::TextUnformatted("[ Game Mode ]");
    ImGui::Indent();
    {
        ImGui::BeginGroup();
        {
            PGEcfgVariable& cvarSvGamemode = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvGamemode];
            ImGui::AlignTextToFramePadding();

            assert(m_pMapPlayers);

            // dont forget there is also 3-param version of RadioButton
            if (ImGui::RadioButton("Deathmatch (Free for All)##rbtn_gm", cvarSvGamemode.getAsInt() == static_cast<int>(GameModeType::DeathMatch)))
            {
                cvarSvGamemode.Set(static_cast<int>(GameModeType::DeathMatch));
                GameMode::createGameMode(GameModeType::DeathMatch, *m_pMapPlayers);
                PGEcfgVariable& cvarSvMapPickupableItemsPresent = m_pPge->getConfigProfiles().getVars()[proofps_dd::Maps::szCVarSvMapPickupableItemsPresent];
                cvarSvMapPickupableItemsPresent.Set(true);
            }
            if (ImGui::RadioButton("Team Deathmatch##rbtn_gm", cvarSvGamemode.getAsInt() == static_cast<int>(GameModeType::TeamDeathMatch)))
            {
                cvarSvGamemode.Set(static_cast<int>(GameModeType::TeamDeathMatch));
                GameMode::createGameMode(GameModeType::TeamDeathMatch, *m_pMapPlayers);
                PGEcfgVariable& cvarSvMapPickupableItemsPresent = m_pPge->getConfigProfiles().getVars()[proofps_dd::Maps::szCVarSvMapPickupableItemsPresent];
                cvarSvMapPickupableItemsPresent.Set(true);
            }
            if (ImGui::RadioButton("Team Round Game##rbtn_gm", cvarSvGamemode.getAsInt() == static_cast<int>(GameModeType::TeamRoundGame)))
            {
                cvarSvGamemode.Set(static_cast<int>(GameModeType::TeamRoundGame));
                GameMode::createGameMode(GameModeType::TeamRoundGame, *m_pMapPlayers);
                PGEcfgVariable& cvarSvMapPickupableItemsPresent = m_pPge->getConfigProfiles().getVars()[proofps_dd::Maps::szCVarSvMapPickupableItemsPresent];
                PGEcfgVariable& cvarSvRgmFinance = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvRgmFinance];
                cvarSvMapPickupableItemsPresent.Set(!cvarSvRgmFinance.getAsBool());
            }

            if (!GameMode::getGameMode()->isTeamBasedGame())
            {
                ImGui::BeginDisabled(true);
            }

            PGEcfgVariable& cvarSvTdmFriendlyFire = m_pPge->getConfigProfiles().getVars()[TeamDeathMatchMode::szCvarSvTdmFriendlyFire];
            ImGui::AlignTextToFramePadding();
            static std::string sHintSvTdmFriendlyFire; // static so it is built up by addHintToItemByCVar() only once
            addHintToItemByCVar(sHintSvTdmFriendlyFire, cvarSvTdmFriendlyFire);
            ImGui::TextUnformatted("Friendly Fire:");
            ImGui::SameLine();
            bool bSvTdmFriendlyFire = cvarSvTdmFriendlyFire.getAsBool();
            if (ImGui::Checkbox("##cbTdmFriendlyFire", &bSvTdmFriendlyFire))
            {
                cvarSvTdmFriendlyFire.Set(bSvTdmFriendlyFire);
            }

            PGEcfgVariable& cvarSvMapTeamSpawnGroups = m_pPge->getConfigProfiles().getVars()[Maps::szCVarSvMapTeamSpawnGroups];
            ImGui::AlignTextToFramePadding();
            static std::string sHintSvMapTeamSpawnGroups; // static so it is built up by addHintToItemByCVar() only once
            addHintToItemByCVar(sHintSvMapTeamSpawnGroups, cvarSvMapTeamSpawnGroups);
            ImGui::TextUnformatted("Team Spawn Groups:");
            ImGui::SameLine();
            bool bSvMapTeamSpawnGroups = cvarSvMapTeamSpawnGroups.getAsBool();
            if (ImGui::Checkbox("##cbMapTeamSpawnGroups", &bSvMapTeamSpawnGroups))
            {
                cvarSvMapTeamSpawnGroups.Set(bSvMapTeamSpawnGroups);
            }

            if (!GameMode::getGameMode()->isTeamBasedGame())
            {
                ImGui::EndDisabled();
            }

            if (GameMode::getGameMode()->isRoundBased())
            {
                PGEcfgVariable& cvarSvRgmRoundTimeLimitSecs = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvRgmRoundTimeLimit];
                ImGui::AlignTextToFramePadding();
                static std::string sHintSvRgmRoundTimeLimit; // static so it is built up by addHintToItemByCVar() only once
                addHintToItemByCVar(sHintSvRgmRoundTimeLimit, cvarSvRgmRoundTimeLimitSecs);
                ImGui::TextUnformatted("Round Time Limit  :");
                ImGui::SameLine();
                int nCvarSvRgmRoundTimeLimitSecs = cvarSvRgmRoundTimeLimitSecs.getAsInt();
                ImGui::PushItemWidth(100);
                if (ImGui::InputInt("seconds##inputSvRgmRoundTimeLimit", &nCvarSvRgmRoundTimeLimitSecs, 60, 1))
                {
                    nCvarSvRgmRoundTimeLimitSecs = std::max(GameMode::nSvRgmRoundTimeLimitSecsMin, std::min(GameMode::nSvRgmRoundTimeLimitSecsMax, nCvarSvRgmRoundTimeLimitSecs));
                    cvarSvRgmRoundTimeLimitSecs.Set(nCvarSvRgmRoundTimeLimitSecs);
                }
                ImGui::PopItemWidth();

                PGEcfgVariable& cvarSvRgmRoundPrepareTimeSecs = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvRgmRoundPrepareTime];
                ImGui::AlignTextToFramePadding();
                static std::string sHintSvRgmRoundPrepareTimeSecs; // static so it is built up by addHintToItemByCVar() only once
                addHintToItemByCVar(sHintSvRgmRoundPrepareTimeSecs, cvarSvRgmRoundPrepareTimeSecs);
                ImGui::TextUnformatted("Round Prepare Time:");
                ImGui::SameLine();
                int nCvarSvRgmRoundPrepareTimeSecs = cvarSvRgmRoundPrepareTimeSecs.getAsInt();
                ImGui::PushItemWidth(100);
                if (ImGui::InputInt("seconds##inputSvRgmRoundPrepareTimeSecs", &nCvarSvRgmRoundPrepareTimeSecs, 1, 1))
                {
                    nCvarSvRgmRoundPrepareTimeSecs = std::max(GameMode::nSvRgmRoundPrepareTimeSecsMin, std::min(GameMode::nSvRgmRoundPrepareTimeSecsMax, nCvarSvRgmRoundPrepareTimeSecs));
                    cvarSvRgmRoundPrepareTimeSecs.Set(nCvarSvRgmRoundPrepareTimeSecs);
                }
                ImGui::PopItemWidth();

                PGEcfgVariable& cvarSvRgmFinance = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvRgmFinance];
                ImGui::AlignTextToFramePadding();
                static std::string sHintSvRgmFinance; // static so it is built up by addHintToItemByCVar() only once
                addHintToItemByCVar(sHintSvRgmFinance, cvarSvRgmFinance);
                ImGui::TextUnformatted("Finance:");
                ImGui::SameLine();
                bool bSvRgmFinance = cvarSvRgmFinance.getAsBool();
                if (ImGui::Checkbox("##cbFinance", &bSvRgmFinance))
                {
                    cvarSvRgmFinance.Set(bSvRgmFinance);

                    PGEcfgVariable& cvarSvMapPickupableItemsPresent = m_pPge->getConfigProfiles().getVars()[proofps_dd::Maps::szCVarSvMapPickupableItemsPresent];
                    cvarSvMapPickupableItemsPresent.Set(!bSvRgmFinance);
                }

                if (!bSvRgmFinance)
                {
                    ImGui::BeginDisabled(true);
                }

                PGEcfgVariable& cvarSvRgmMarketOpenDurationSecs = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvRgmMarketOpenDurationSecs];
                ImGui::AlignTextToFramePadding();
                static std::string sHintSvRgmMarketOpenDurationSecs; // static so it is built up by addHintToItemByCVar() only once
                addHintToItemByCVar(sHintSvRgmMarketOpenDurationSecs, cvarSvRgmMarketOpenDurationSecs);
                ImGui::TextUnformatted("Market Open Time  :");
                ImGui::SameLine();
                int nCvarSvRgmMarketOpenDurationSecs = cvarSvRgmMarketOpenDurationSecs.getAsInt();
                ImGui::PushItemWidth(100);
                if (ImGui::InputInt("seconds##inputSvRgmMarketOpenDurationSecs", &nCvarSvRgmMarketOpenDurationSecs, 1, 1))
                {
                    nCvarSvRgmMarketOpenDurationSecs = std::max(GameMode::nSvRgmMarketOpenDurationSecsMin, std::min(GameMode::nSvRgmMarketOpenDurationSecsMax, nCvarSvRgmMarketOpenDurationSecs));
                    cvarSvRgmMarketOpenDurationSecs.Set(nCvarSvRgmMarketOpenDurationSecs);
                }
                ImGui::PopItemWidth();

                PGEcfgVariable& cvarSvRgmTrading = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvRgmTrading];
                ImGui::AlignTextToFramePadding();
                static std::string sHintSvRgmTrading; // static so it is built up by addHintToItemByCVar() only once
                addHintToItemByCVar(sHintSvRgmTrading, cvarSvRgmTrading);
                ImGui::TextUnformatted("Trading:");
                ImGui::SameLine();
                bool bSvRgmTrading = cvarSvRgmTrading.getAsBool();
                if (ImGui::Checkbox("##cbTrading", &bSvRgmTrading))
                {
                    cvarSvRgmTrading.Set(bSvRgmTrading);
                }

                if (!bSvRgmFinance)
                {
                    ImGui::EndDisabled();
                }
            }
        }
        ImGui::EndGroup();
    }
    ImGui::Unindent();

    ImGui::Separator();

    ImGui::TextUnformatted("[ Game Goal ]");
    ImGui::Indent();
    {
        if (!GameMode::getGameMode()->isRoundBased())
        {
            PGEcfgVariable& cvarSvDmFragLimit = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvDmFragLimit];
            ImGui::AlignTextToFramePadding();
            static std::string sHintSvDmFragLimit; // static so it is built up by addHintToItemByCVar() only once
            addHintToItemByCVar(sHintSvDmFragLimit, cvarSvDmFragLimit);
            ImGui::TextUnformatted("Frag Limit:");
            ImGui::SameLine();
            int nCvarSvDmFragLimit = cvarSvDmFragLimit.getAsInt();
            ImGui::PushItemWidth(100);
            if (ImGui::InputInt("frags##inputSvDmFragLimit", &nCvarSvDmFragLimit, 1, 10))
            {
                nCvarSvDmFragLimit = std::max(GameMode::nSvDmFragLimitMin, std::min(GameMode::nSvDmFragLimitMax, nCvarSvDmFragLimit));
                cvarSvDmFragLimit.Set(nCvarSvDmFragLimit);
            }
            ImGui::PopItemWidth();
        }
        else
        {
            PGEcfgVariable& cvarSvRgmRoundWinLimit = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvRgmRoundWinLimit];
            ImGui::AlignTextToFramePadding();
            static std::string sHintSvRgmRoundWinLimit; // static so it is built up by addHintToItemByCVar() only once
            addHintToItemByCVar(sHintSvRgmRoundWinLimit, cvarSvRgmRoundWinLimit);
            ImGui::TextUnformatted("Win Limit :");
            ImGui::SameLine();
            int nCvarSvRgmRoundWinLimit = cvarSvRgmRoundWinLimit.getAsInt();
            ImGui::PushItemWidth(100);
            if (ImGui::InputInt("rounds##inputSvRgmRoundWinLimit", &nCvarSvRgmRoundWinLimit, 1, 10))
            {
                nCvarSvRgmRoundWinLimit = std::max(GameMode::nSvRgmRoundWinLimitMin, std::min(GameMode::nSvRgmRoundWinLimitMax, nCvarSvRgmRoundWinLimit));
                cvarSvRgmRoundWinLimit.Set(nCvarSvRgmRoundWinLimit);
            }
            ImGui::PopItemWidth();
        }

        PGEcfgVariable& cvarSvDmTimeLimit = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvGmTimeLimit];
        ImGui::AlignTextToFramePadding();
        static std::string sHintSvDmTimeLimit; // static so it is built up by addHintToItemByCVar() only once
        addHintToItemByCVar(sHintSvDmTimeLimit, cvarSvDmTimeLimit);
        ImGui::TextUnformatted("Time Limit:");
        ImGui::SameLine();
        int nCvarSvDmTimeLimit = cvarSvDmTimeLimit.getAsInt();
        ImGui::PushItemWidth(100);
        if (ImGui::InputInt("seconds##inputSvDmTimeLimit", &nCvarSvDmTimeLimit, 60, 1))
        {
            nCvarSvDmTimeLimit = std::max(GameMode::nSvGmTimeLimitSecsMin, std::min(GameMode::nSvGmTimeLimitSecsMax, nCvarSvDmTimeLimit));
            cvarSvDmTimeLimit.Set(nCvarSvDmTimeLimit);
        }
        ImGui::PopItemWidth();
    } // end Game Goal
    ImGui::Unindent();

    ImGui::Separator();
    
    drawCreateGameServerMapSelection();
} // drawTabCreateGameServerSettings()

void proofps_dd::GUI::drawTabCreateGameServerTweaks()
{
    PGEcfgVariable& cvarTickrate = m_pPge->getConfigProfiles().getVars()[CVAR_TICKRATE];
    bool bTR60Hz = cvarTickrate.getAsUInt() == 60u;

    ImGui::BeginGroup();
    {
        ImGui::AlignTextToFramePadding();
        static std::string sHintTickrate; // static so it is built up by addHintToItemByCVar() only once
        addHintToItemByCVar(sHintTickrate, cvarTickrate);
        ImGui::TextUnformatted("Tickrate:");

        ImGui::SameLine();
        if (ImGui::RadioButton("High (60 Hz)##tickrate", bTR60Hz))
        {
            cvarTickrate.Set(60u);
            bTR60Hz = false;
            m_pConfig->validate(); // easy way to force other depending CVARs also to have valid value, like CVAR_CL_UPDATERATE in this case
        }

        ImGui::SameLine();
        if (ImGui::RadioButton("Low (20 Hz)##tickrate", !bTR60Hz))
        {
            cvarTickrate.Set(20u);
            bTR60Hz = false;
            m_pConfig->validate(); // easy way to force other depending CVARs also to have valid value, like CVAR_CL_UPDATERATE in this case
        }
    }
    ImGui::EndGroup();

    ImGui::BeginGroup();
    {
        PGEcfgVariable& cvarClientUpdateRate = m_pPge->getConfigProfiles().getVars()[CVAR_CL_UPDATERATE];
        const bool bClUR60Hz = cvarClientUpdateRate.getAsUInt() == 60u;

        ImGui::AlignTextToFramePadding();
        static std::string sHintClientUpdateRate; // static so it is built up by addHintToItemByCVar() only once
        addHintToItemByCVar(sHintClientUpdateRate, cvarClientUpdateRate);
        ImGui::TextUnformatted("Client Updates:");

        ImGui::SameLine();
        // this is configuration logic here forced on the GUI, I dont know how I could avoid this special disabling/enabling behavior here,
        // but it is NOT mandatory since validate() forces all values to be correct, causing proper display of the radiobuttons too, just
        // I want to disable the invalid option too!
        if (!bTR60Hz)
        {
            ImGui::BeginDisabled(true);
        }
        if (ImGui::RadioButton("High (60 Hz)##clupdaterate", bClUR60Hz))
        {
            cvarClientUpdateRate.Set(60u);
            m_pConfig->validate(); // easy way to allow or disallow this change to take effect based on dependee CVARs, like CVAR_TICKRATE in this case
        }
        if (!bTR60Hz)
        {
            ImGui::EndDisabled();
        }

        ImGui::SameLine();
        if (ImGui::RadioButton("Low (20 Hz)##clupdaterate", !bClUR60Hz))
        {
            cvarClientUpdateRate.Set(20u);
            m_pConfig->validate(); // easy way to allow or disallow this change to take effect based on dependee CVARs, like CVAR_TICKRATE in this case
        }
    }
    ImGui::EndGroup();

    PGEcfgVariable& cvarSvAttackDamageMultiplier = m_pPge->getConfigProfiles().getVars()[Player::szCvarSvAttackDamageMultiplier];
    ImGui::AlignTextToFramePadding();
    static std::string sHintSvAttackDamageMultiplier; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintSvAttackDamageMultiplier, cvarSvAttackDamageMultiplier);
    ImGui::TextUnformatted("Attack Damage Multiplier:");
    ImGui::SameLine();
    float fSvAttackDamageMultiplier = cvarSvAttackDamageMultiplier.getAsFloat();
    ImGui::PushItemWidth(70);
    if (ImGui::SliderFloat(
        "x##sliderSvAttackDamageMultiplier",
        &fSvAttackDamageMultiplier,
        0.1f, 1.0f, "%.1f",
        ImGuiSliderFlags_AlwaysClamp))
    {
        cvarSvAttackDamageMultiplier.Set(fSvAttackDamageMultiplier);
    }
    ImGui::PopItemWidth();

    PGEcfgVariable& cvarSvFallDamageMultiplier = m_pPge->getConfigProfiles().getVars()[CVAR_SV_FALL_DAMAGE_MULTIPLIER];
    ImGui::AlignTextToFramePadding();
    static std::string sHintSvFallDamageMultiplier; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintSvFallDamageMultiplier, cvarSvFallDamageMultiplier);
    ImGui::TextUnformatted("Fall Damage Multiplier  :");
    ImGui::SameLine();
    int nSvFallDamageMultiplier = cvarSvFallDamageMultiplier.getAsInt();
    ImGui::PushItemWidth(70);
    if (ImGui::SliderInt(
        "x##sliderSvFallDamageMultiplier",
        &nSvFallDamageMultiplier,
        0, 10, "%d",
        ImGuiSliderFlags_AlwaysClamp))
    {
        cvarSvFallDamageMultiplier.Set(nSvFallDamageMultiplier);
    }
    ImGui::PopItemWidth();

    PGEcfgVariable& cvarSvMovingAffectsAim = m_pPge->getConfigProfiles().getVars()[Player::szCVarSvMovingAffectsAim];
    ImGui::AlignTextToFramePadding();
    static std::string sHintSvMovingAffectsAim; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintSvMovingAffectsAim, cvarSvMovingAffectsAim);
    ImGui::TextUnformatted("Player Movement Affects Aim Accuracy:");
    ImGui::SameLine();
    bool bSvMovingAffectsAim = cvarSvMovingAffectsAim.getAsBool();
    if (ImGui::Checkbox("##cbMovingAffectsAim", &bSvMovingAffectsAim))
    {
        cvarSvMovingAffectsAim.Set(bSvMovingAffectsAim);
    }

    ImGui::BeginGroup();
    {
        PGEcfgVariable& cvarSvAllowStrafeMidAir = m_pPge->getConfigProfiles().getVars()[CVAR_SV_ALLOW_STRAFE_MID_AIR];

        ImGui::AlignTextToFramePadding();
        static std::string sHintMidAirStrafe; // static so it is built up by addHintToItemByCVar() only once
        addHintToItemByCVar(sHintMidAirStrafe, cvarSvAllowStrafeMidAir);
        ImGui::TextUnformatted("Mid-Air Strafe:");

        ImGui::SameLine();
        if (ImGui::RadioButton("Full##midairstrafe",
            cvarSvAllowStrafeMidAir.getAsBool() &&
            m_pPge->getConfigProfiles().getVars()[CVAR_SV_ALLOW_STRAFE_MID_AIR_FULL].getAsBool()))
        {
            cvarSvAllowStrafeMidAir.Set(true);
            m_pPge->getConfigProfiles().getVars()[CVAR_SV_ALLOW_STRAFE_MID_AIR_FULL].Set(true);
        }

        ImGui::SameLine();
        if (ImGui::RadioButton("Moderate##midairstrafe",
            cvarSvAllowStrafeMidAir.getAsBool() &&
            !m_pPge->getConfigProfiles().getVars()[CVAR_SV_ALLOW_STRAFE_MID_AIR_FULL].getAsBool()))
        {
            cvarSvAllowStrafeMidAir.Set(true);
            m_pPge->getConfigProfiles().getVars()[CVAR_SV_ALLOW_STRAFE_MID_AIR_FULL].Set(false);
        }

        ImGui::SameLine();
        if (ImGui::RadioButton("Off##midairstrafe", !cvarSvAllowStrafeMidAir.getAsBool()))
        {
            cvarSvAllowStrafeMidAir.Set(false);
            m_pPge->getConfigProfiles().getVars()[CVAR_SV_ALLOW_STRAFE_MID_AIR_FULL].Set(false);
        }
    }
    ImGui::EndGroup();

    PGEcfgVariable& cvarSvSomersaultMidAirAutoCrouch = m_pPge->getConfigProfiles().getVars()[Player::szCVarSvSomersaultMidAirAutoCrouch];
    ImGui::AlignTextToFramePadding();
    static std::string sHintSvSomersaultMidAirAutoCrouch; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintSvSomersaultMidAirAutoCrouch, cvarSvSomersaultMidAirAutoCrouch);
    ImGui::TextUnformatted("Mid-Air Somersault Auto-Crouch:");
    ImGui::SameLine();
    bool bSvSomersaultMidAirAutoCrouch = cvarSvSomersaultMidAirAutoCrouch.getAsBool();
    if (ImGui::Checkbox("##cbSomersaultMidAirAutoCrouch", &bSvSomersaultMidAirAutoCrouch))
    {
        cvarSvSomersaultMidAirAutoCrouch.Set(bSvSomersaultMidAirAutoCrouch);
    }

    PGEcfgVariable& cvarSvSomersaultMidAirJumpForceMultiplier = m_pPge->getConfigProfiles().getVars()[Player::szCVarSvSomersaultMidAirJumpForceMultiplier];
    ImGui::AlignTextToFramePadding();
    static std::string sHintSvSomersaultMidAirJumpForceMultiplier; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintSvSomersaultMidAirJumpForceMultiplier, cvarSvSomersaultMidAirJumpForceMultiplier);
    ImGui::TextUnformatted("Mid-Air Somersault Jump Force Multiplier:");
    ImGui::SameLine();
    float fSvSomersaultMidAirJumpForceMultiplier = cvarSvSomersaultMidAirJumpForceMultiplier.getAsFloat();
    ImGui::PushItemWidth(70);
    if (ImGui::SliderFloat(
        "x##sliderSomersaultMidAirJumpForceMultiplier",
        &fSvSomersaultMidAirJumpForceMultiplier,
        1.0f, 2.0f, "%.1f",
        ImGuiSliderFlags_AlwaysClamp))
    {
        cvarSvSomersaultMidAirJumpForceMultiplier.Set(fSvSomersaultMidAirJumpForceMultiplier);
    }
    ImGui::PopItemWidth();

    PGEcfgVariable& cvarSvDmPlayerRespawnDelaySecs = m_pPge->getConfigProfiles().getVars()[Player::szCVarSvDmRespawnDelaySecs];
    ImGui::AlignTextToFramePadding();
    static std::string sHintSvDmRespawnDelaySecs; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintSvDmRespawnDelaySecs, cvarSvDmPlayerRespawnDelaySecs);
    ImGui::TextUnformatted("Player Respawn Delay:");
    ImGui::SameLine();
    int nSvDmPlayerRespawnDelaySecs = cvarSvDmPlayerRespawnDelaySecs.getAsInt();
    ImGui::PushItemWidth(70);
    if (ImGui::SliderInt(
        "seconds##sliderSvDmPlayerRespawnDelaySecs",
        &nSvDmPlayerRespawnDelaySecs,
        0, 5, "%d",
        ImGuiSliderFlags_AlwaysClamp))
    {
        cvarSvDmPlayerRespawnDelaySecs.Set(nSvDmPlayerRespawnDelaySecs);
    }
    ImGui::PopItemWidth();

    PGEcfgVariable& cvarSvDmPlayerRespawnInvulnerabilityDelaySecs = m_pPge->getConfigProfiles().getVars()[Player::szCVarSvDmRespawnInvulnerabilityDelaySecs];
    ImGui::AlignTextToFramePadding();
    static std::string sHintSvDmRespawnInvulnerabilityDelaySecs; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintSvDmRespawnInvulnerabilityDelaySecs, cvarSvDmPlayerRespawnInvulnerabilityDelaySecs);
    ImGui::TextUnformatted("Player Respawn Invulnerability Delay:");
    ImGui::SameLine();
    int nSvDmPlayerRespawnInvulnerabilityDelaySecs = cvarSvDmPlayerRespawnInvulnerabilityDelaySecs.getAsInt();
    ImGui::PushItemWidth(70);
    if (ImGui::SliderInt(
        "seconds##sliderSvDmPlayerRespawnInvulnerabilityDelaySecs",
        &nSvDmPlayerRespawnInvulnerabilityDelaySecs,
        0, 3, "%d",
        ImGuiSliderFlags_AlwaysClamp))
    {
        cvarSvDmPlayerRespawnInvulnerabilityDelaySecs.Set(nSvDmPlayerRespawnInvulnerabilityDelaySecs);
    }
    ImGui::PopItemWidth();

    PGEcfgVariable& cvarSvRgmInitialFiatBudget = m_pPge->getConfigProfiles().getVars()[GameMode::szCvarSvRgmInitialFiatBudget];
    ImGui::AlignTextToFramePadding();
    static std::string sHintSvRgmInitialFiatBudget; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintSvRgmInitialFiatBudget, cvarSvRgmInitialFiatBudget);
    ImGui::TextUnformatted("Player Initial Fiat Budget:");
    ImGui::SameLine();
    int nCvarSvRgmInitialFiatBudget = cvarSvRgmInitialFiatBudget.getAsInt();
    ImGui::PushItemWidth(120);
    if (ImGui::InputInt("USD##inputSvRgmInitialFiatBudget", &nCvarSvRgmInitialFiatBudget, 800, 1))
    {
        nCvarSvRgmInitialFiatBudget = std::max(GameMode::nSvRgmInitialFiatBudgetMin, std::min(GameMode::nSvRgmInitialFiatBudgetMax, nCvarSvRgmInitialFiatBudget));
        cvarSvRgmInitialFiatBudget.Set(nCvarSvRgmInitialFiatBudget);
    }
    ImGui::PopItemWidth();
} // drawTabCreateGameServerTweaks()

void proofps_dd::GUI::drawCreateGameMenu(const float& fRemainingSpaceY)
{
    assert(m_pMaps);

    // fContentHeight is now calculated manually, in future it should be calculated somehow automatically by pre-defining abstract elements
    constexpr float fContentHeight = 400.f;
    const float fContentStartY = calcContentStartY(fContentHeight, fRemainingSpaceY);

    ImGui::SetCursorPos(ImVec2(20, fContentStartY));
    ImGui::TextUnformatted("[  C R E A T E  G A M E  ]");

    ImGui::Separator();
    ImGui::Indent();

    drawPlayerNameInputBox();

    ImGui::Separator();  // in newer Dear ImGUI there is another separator that can contain a text too!

    if (ImGui::BeginTabBar("CreateServerTabBar", ImGuiTabBarFlags_None | ImGuiTabBarFlags_NoCloseWithMiddleMouseButton))
    {
        if (ImGui::BeginTabItem("Server Settings"))
        {
            drawTabCreateGameServerSettings();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Tweaks"))
        {
            drawTabCreateGameServerTweaks();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }   

    ImGui::Separator();

    if (ImGui::Button("< BACK"))
    {
        m_pConfig->validate();
        if (!m_pPge->getConfigProfiles().writeConfiguration())
        {
            getConsole().EOLn("ERROR: failed to save current config profile!");
        }
        if (!m_pMaps->getMapcycle().mapcycleSaveToFile())
        {
            getConsole().EOLn("ERROR: failed to save mapcycle!");
        }
        m_currentMenuInMainMenu = MainMenuState::Main;
    }
    ImGui::SameLine();
    
    if (ImGui::Button("START >"))
    {
        m_pConfig->validate();

        assert(GameMode::getGameMode());
        GameMode::getGameMode()->fetchConfig(m_pPge->getConfigProfiles(), m_pPge->getNetwork());
        // we do a restart now to clear any possible remaining stuff from a previous session
        GameMode::getGameMode()->restart(m_pPge->getNetwork());

        if (m_pMaps->serverDecideFirstMapAndUpdateNextMapToBeLoaded().empty())
        {            
            getConsole().EOLn("ERROR: Server is unable to select first map!");
            PGE::showErrorDialog("Server is unable to select first map!");
        }
        else
        {
            m_pPge->getConfigProfiles().getVars()[pge_network::PgeINetwork::CVAR_NET_SERVER].Set(true);
            if (!m_pPge->getConfigProfiles().writeConfiguration())
            {
                getConsole().EOLn("ERROR: failed to save current config profile!");
            }
            if (!m_pMaps->getMapcycle().mapcycleSaveToFile())
            {
                getConsole().EOLn("ERROR: failed to save mapcycle!");
            }
            if (!m_pNetworking->isServer() && !m_pNetworking->reinitializeNetworking())
            {
                getConsole().EOLn("ERROR: failed to reinitialize networking subsystem: switch from client to server mode!");
            }
            m_currentMenuInMainMenu = MainMenuState::None;
            m_pPge->getPure().getWindow().SetCursorVisible(false);
        }
    }

    ImGui::Unindent();
} // drawCreateGameMenu

static int filterIPv4AddressCb(ImGuiInputTextCallbackData* data)
{
    if ((data->EventChar >= '0') && (data->EventChar <= '9') || (data->EventChar == '.'))
    {
        return 0;
    }
    return 1;
}

static bool isValidIPv4(const char* IPAddress)
{
    // this is a low-effort validity checker, later when IPv6 will be supported I will simply use arpa/inet.h or winsock2.h and call
    // the appropriate converter function to check for validity.
    int a, b, c, d;
    if (sscanf_s(IPAddress, "%d.%d.%d.%d", &a, &b, &c, &d) == 4)
    {
        return (a >= 0) && (b >= 0) && (c >= 0) && (d >= 0) && (a < 256) && (b < 256) && (c < 256) && (d < 256);
    }
    return false;
}

void proofps_dd::GUI::drawJoinGameMenu(const float& fRemainingSpaceY)
{
    // fContentHeight is now calculated manually, in future it should be calculated somehow automatically by pre-defining abstract elements
    constexpr float fContentHeight = 105.f;
    const float fContentStartY = calcContentStartY(fContentHeight, fRemainingSpaceY);

    ImGui::SetCursorPos(ImVec2(20, fContentStartY));
    ImGui::TextUnformatted("[  J O I N  G A M E  ]");

    ImGui::Separator();
    ImGui::Indent();

    const auto fInputBoxPosX = drawPlayerNameInputBox();

    ImGui::Separator();

    PGEcfgVariable& cvarClServerIp = m_pPge->getConfigProfiles().getVars()[Networking::szCVarClServerIp];

    ImGui::AlignTextToFramePadding();
    static std::string sHintClServerIp; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintClServerIp, cvarClServerIp);
    ImGui::TextUnformatted("Server IP:");

    ImGui::SameLine(fInputBoxPosX);
    static char szServerIP[16];
    strncpy_s(
        szServerIP,
        sizeof(szServerIP),
        cvarClServerIp.getAsString().c_str(),
        cvarClServerIp.getAsString().length());
    ImGui::PushItemWidth(200);
    const bool bIpAddrValid = isValidIPv4(szServerIP);
    if (!bIpAddrValid)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.0f, 0.0f, 1.0f));
    }
    if (ImGui::InputText("##inputServerIP", szServerIP, IM_ARRAYSIZE(szServerIP), ImGuiInputTextFlags_CallbackCharFilter, filterIPv4AddressCb))
    {
        cvarClServerIp.Set(szServerIP);
    }
    if (!bIpAddrValid)
    {
        ImGui::PopStyleColor();
    }
    ImGui::PopItemWidth();

    ImGui::Separator();

    if (ImGui::Button("< BACK"))
    {
        m_pConfig->validate();
        if (bIpAddrValid && !m_pPge->getConfigProfiles().writeConfiguration())
        {
            getConsole().EOLn("ERROR: failed to save current config profile!");
        }
        m_currentMenuInMainMenu = MainMenuState::Main;
    }
    ImGui::SameLine();
    
    if (ImGui::Button("JOIN >"))
    {
        if (bIpAddrValid)
        {
            m_pConfig->validate();
            m_pPge->getConfigProfiles().getVars()[pge_network::PgeINetwork::CVAR_NET_SERVER].Set(false);
            if (!m_pPge->getConfigProfiles().writeConfiguration())
            {
                getConsole().EOLn("ERROR: failed to save current config profile!");
            }
            if (m_pNetworking->isServer() && !m_pNetworking->reinitializeNetworking())
            {
                getConsole().EOLn("ERROR: failed to reinitialize networking subsystem: switch from server to client mode!");
            }
            m_currentMenuInMainMenu = MainMenuState::None;
            m_pPge->getPure().getWindow().SetCursorVisible(false);
        }
    }

    ImGui::Unindent();
} // drawJoinGameMenu

void proofps_dd::GUI::drawTabWeaponSettings()
{
    ImGui::BeginGroup();
    {
        PGEcfgVariable& cvarClWpnAutoSwitchWhenPickedUpNewWeapon = m_pPge->getConfigProfiles().getVars()[szCvarClWpnAutoSwitchWhenPickedUpNewWeapon];
        ImGui::AlignTextToFramePadding();
        static std::string sHintClWpnAutoSwitchWhenPickedUpNewWeapon; // static so it is built up by addHintToItemByCVar() only once
        addHintToItemByCVar(sHintClWpnAutoSwitchWhenPickedUpNewWeapon, cvarClWpnAutoSwitchWhenPickedUpNewWeapon);
        ImGui::TextUnformatted("Pickup-Induced Auto-Switch to NEW Weapon:");
        ImGui::Indent();

        // dont forget there is also 3-param version of RadioButton
        if (ImGui::RadioButton("Always Auto-Switch to New##PickupNewWpn", cvarClWpnAutoSwitchWhenPickedUpNewWeapon.getAsString() == szCvarClWpnAutoSwitchWhenPickedUpNewWeaponBehaviorValueAutoSwitchAlways))
        {
            cvarClWpnAutoSwitchWhenPickedUpNewWeapon.Set(szCvarClWpnAutoSwitchWhenPickedUpNewWeaponBehaviorValueAutoSwitchAlways);
        }
        if (ImGui::RadioButton("Auto-Switch to New if Better than Current##PickupNewWpn", cvarClWpnAutoSwitchWhenPickedUpNewWeapon.getAsString() == szCvarClWpnAutoSwitchWhenPickedUpNewWeaponBehaviorValueAutoSwitchIfBetter))
        {
            cvarClWpnAutoSwitchWhenPickedUpNewWeapon.Set(szCvarClWpnAutoSwitchWhenPickedUpNewWeaponBehaviorValueAutoSwitchIfBetter);
        }
        if (ImGui::RadioButton("Auto-Switch to New if Current is Empty##PickupNewWpn", cvarClWpnAutoSwitchWhenPickedUpNewWeapon.getAsString() == szCvarClWpnAutoSwitchWhenPickedUpNewWeaponBehaviorValueAutoSwitchIfEmpty))
        {
            cvarClWpnAutoSwitchWhenPickedUpNewWeapon.Set(szCvarClWpnAutoSwitchWhenPickedUpNewWeaponBehaviorValueAutoSwitchIfEmpty);
        }
        ImGui::Unindent();
    }
    ImGui::EndGroup();

    PGEcfgVariable& cvarClWpnAutoSwitchWhenPickedUpAnyAmmoEmptyMag =
        m_pPge->getConfigProfiles().getVars()[szCvarClWpnAutoSwitchWhenPickedUpAnyAmmoEmptyMag];
    bool bWpnAutoSwitchWhenPickedUpAnyAmmoEmptyMag = cvarClWpnAutoSwitchWhenPickedUpAnyAmmoEmptyMag.getAsBool();
    ImGui::AlignTextToFramePadding();
    static std::string sHintClWpnAutoSwitchWhenPickedUpAnyAmmoEmptyMag; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintClWpnAutoSwitchWhenPickedUpAnyAmmoEmptyMag, cvarClWpnAutoSwitchWhenPickedUpAnyAmmoEmptyMag);
    ImGui::TextUnformatted("Pickup-Induced Auto-Switch to ANY, if Current is Empty:");
    ImGui::SameLine();
    if (ImGui::Checkbox("##cbWpnAutoSwitchWhenPickedUpAnyAmmoEmptyMag", &bWpnAutoSwitchWhenPickedUpAnyAmmoEmptyMag))
    {
        cvarClWpnAutoSwitchWhenPickedUpAnyAmmoEmptyMag.Set(bWpnAutoSwitchWhenPickedUpAnyAmmoEmptyMag);
    }

    PGEcfgVariable& cvarClWpnAutoReloadWhenSwitchedToOrPickedUpAmmoEmptyMagNonemptyUnmag =
        m_pPge->getConfigProfiles().getVars()[szCvarClWpnAutoReloadWhenSwitchedToOrPickedUpAmmoEmptyMagNonemptyUnmag];
    bool bWpnAutoReloadWhenSwitchedToOrPickedUpAmmoEmptyMagNonemptyUnmag = cvarClWpnAutoReloadWhenSwitchedToOrPickedUpAmmoEmptyMagNonemptyUnmag.getAsBool();
    ImGui::AlignTextToFramePadding();
    static std::string sHintClWpnAutoReloadWhenSwitchedToEmptyMagNonemptyUnmag; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintClWpnAutoReloadWhenSwitchedToEmptyMagNonemptyUnmag, cvarClWpnAutoReloadWhenSwitchedToOrPickedUpAmmoEmptyMagNonemptyUnmag);
    ImGui::TextUnformatted("Pickup-/Switch-Induced Auto-Reload:");
    ImGui::SameLine();
    if (ImGui::Checkbox("##cbWpnAutoReloadWhenSwitchedToOrPickedUpAmmoEmptyMagNonemptyUnmag", &bWpnAutoReloadWhenSwitchedToOrPickedUpAmmoEmptyMagNonemptyUnmag))
    {
        cvarClWpnAutoReloadWhenSwitchedToOrPickedUpAmmoEmptyMagNonemptyUnmag.Set(bWpnAutoReloadWhenSwitchedToOrPickedUpAmmoEmptyMagNonemptyUnmag);
    }

    ImGui::BeginGroup();
    {
        PGEcfgVariable& cvarClWpnEmptyMagNonemptyUnmagBehavior = m_pPge->getConfigProfiles().getVars()[szCvarClWpnEmptyMagNonemptyUnmagBehavior];
        ImGui::AlignTextToFramePadding();
        static std::string sHintClWpnEmptyMagNonemptyUnmagBehavior; // static so it is built up by addHintToItemByCVar() only once
        addHintToItemByCVar(sHintClWpnEmptyMagNonemptyUnmagBehavior, cvarClWpnEmptyMagNonemptyUnmagBehavior);
        ImGui::TextUnformatted("If Weapon is Empty after Firing, BUT HAS Spare Ammo, then:");
        ImGui::Indent();

        // dont forget there is also 3-param version of RadioButton
        if (ImGui::RadioButton("Auto-Reload Current Weapon##WpnEmptyMagNonempty", cvarClWpnEmptyMagNonemptyUnmagBehavior.getAsString() == szCvarClWpnEmptyMagNonemptyUnmagBehaviorValueAutoReload))
        {
            cvarClWpnEmptyMagNonemptyUnmagBehavior.Set(szCvarClWpnEmptyMagNonemptyUnmagBehaviorValueAutoReload);
        }
        if (ImGui::RadioButton("Auto-Switch to Next Best Non-Empty Weapon##WpnEmptyMagNonempty", cvarClWpnEmptyMagNonemptyUnmagBehavior.getAsString() == szCvarClWpnEmptyMagNonemptyUnmagBehaviorValueAutoSwitchToBestLoaded))
        {
            cvarClWpnEmptyMagNonemptyUnmagBehavior.Set(szCvarClWpnEmptyMagNonemptyUnmagBehaviorValueAutoSwitchToBestLoaded);
        }
        if (ImGui::RadioButton("Auto-Switch to Next Best Reloadable Weapon##WpnEmptyMagNonempty", cvarClWpnEmptyMagNonemptyUnmagBehavior.getAsString() == szCvarClWpnEmptyMagNonemptyUnmagBehaviorValueAutoSwitchToBestReloadable))
        {
            cvarClWpnEmptyMagNonemptyUnmagBehavior.Set(szCvarClWpnEmptyMagNonemptyUnmagBehaviorValueAutoSwitchToBestReloadable);
        }
        if (ImGui::RadioButton("Do Nothing##WpnEmptyMagNonempty", cvarClWpnEmptyMagNonemptyUnmagBehavior.getAsString() == szCvarClWpnEmptyMagNonemptyUnmagBehaviorValueNoop))
        {
            cvarClWpnEmptyMagNonemptyUnmagBehavior.Set(szCvarClWpnEmptyMagNonemptyUnmagBehaviorValueNoop);
        }
        ImGui::Unindent();
    }
    ImGui::EndGroup();

    ImGui::BeginGroup();
    {
        PGEcfgVariable& cvarClWpnEmptyMagEmptyUnmagBehavior = m_pPge->getConfigProfiles().getVars()[szCvarClWpnEmptyMagEmptyUnmagBehavior];
        ImGui::AlignTextToFramePadding();
        static std::string sHintClWpnEmptyMagEmptyUnmagBehavior; // static so it is built up by addHintToItemByCVar() only once
        addHintToItemByCVar(sHintClWpnEmptyMagEmptyUnmagBehavior, cvarClWpnEmptyMagEmptyUnmagBehavior);
        ImGui::TextUnformatted("If Weapon is Empty after Firing, AND has NO Spare Ammo, then:");
        ImGui::Indent();

        // dont forget there is also 3-param version of RadioButton
        if (ImGui::RadioButton("Auto-Switch to Next Best Non-Empty Weapon##WpnEmptyMagEmpty", cvarClWpnEmptyMagEmptyUnmagBehavior.getAsString() == szCvarClWpnEmptyMagEmptyUnmagBehaviorValueAutoSwitchToBestLoaded))
        {
            cvarClWpnEmptyMagEmptyUnmagBehavior.Set(szCvarClWpnEmptyMagEmptyUnmagBehaviorValueAutoSwitchToBestLoaded);
        }
        if (ImGui::RadioButton("Auto-Switch to Next Best Reloadable Weapon##WpnEmptyMagEmpty", cvarClWpnEmptyMagEmptyUnmagBehavior.getAsString() == szCvarClWpnEmptyMagEmptyUnmagBehaviorValueAutoSwitchToBestReloadable))
        {
            cvarClWpnEmptyMagEmptyUnmagBehavior.Set(szCvarClWpnEmptyMagEmptyUnmagBehaviorValueAutoSwitchToBestReloadable);
        }
        if (ImGui::RadioButton("Do Nothing##WpnEmptyMagEmpty", cvarClWpnEmptyMagEmptyUnmagBehavior.getAsString() == szCvarClWpnEmptyMagEmptyUnmagBehaviorValueNoop))
        {
            cvarClWpnEmptyMagEmptyUnmagBehavior.Set(szCvarClWpnEmptyMagEmptyUnmagBehaviorValueNoop);
        }
        ImGui::Unindent();
    }
    ImGui::EndGroup();
} // drawTabWeaponSettings()

void proofps_dd::GUI::drawTabMiscSettings()
{
    PGEcfgVariable& cvarSfxEnabled = m_pPge->getConfigProfiles().getVars()[pge_audio::PgeAudio::CVAR_SFX_ENABLED];
    bool bSfxEnabled = cvarSfxEnabled.getAsBool();
    ImGui::AlignTextToFramePadding();
    static std::string sHintSfxEnabled; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintSfxEnabled, cvarSfxEnabled);
    ImGui::TextUnformatted("Audio:");
    ImGui::SameLine();
    if (ImGui::Checkbox("##cbSfxEnabled", &bSfxEnabled))
    {
        // because onGameInitialized() also loads sounds, we need to restart the whole game when audio is re-enabled!
        // So anyway I'm restarting the game also if we are disabling it here.

        // even tho the user can still cancel, here we always flip the config because we are rendering the checkbox behind the dialog box based on this
        cvarSfxEnabled.Set(bSfxEnabled);

        // IMPORTANT: SAME STRING AS GIVEN TO OpenPopup() should be given to showConfigApplyAndRestartDialogBox() BELOW!
        // Otherwise in next frame, we might end up invoking showConfigApplyAndRestartDialogBox() with different CVAR somewhere above!
        // TODO: make this kind of checkbox into a single function so no mistake can be made!
        ImGui::OpenPopup("Apply Audio Setting");
    }
    showConfigApplyAndRestartDialogBox(cvarSfxEnabled, "Apply Audio Setting");

    PGEcfgVariable& cvarGfxFullscreen = m_pPge->getConfigProfiles().getVars()[PGE::CVAR_GFX_WINDOWED];
    ImGui::AlignTextToFramePadding();
    static std::string sHintGfxFullscreen; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintGfxFullscreen, cvarGfxFullscreen);
    ImGui::TextUnformatted("Fullscreen:");
    ImGui::SameLine();
    bool bFullscreen = !cvarGfxFullscreen.getAsBool();
    if (ImGui::Checkbox("##cbFullscreen", &bFullscreen))
    {
        // even tho the user can still cancel, here we always flip the config because we are rendering the checkbox behind the dialog box based on this
        cvarGfxFullscreen.Set(!bFullscreen);

        // IMPORTANT: SAME STRING AS GIVEN TO OpenPopup() should be given to showConfigApplyAndRestartDialogBox() BELOW!
        // Otherwise in next frame, we might end up invoking showConfigApplyAndRestartDialogBox) with different CVAR somewhere above!
        // TODO: make this kind of checkbox into a single function so no mistake can be made!
        ImGui::OpenPopup("Apply Video Setting");
    }
    showConfigApplyAndRestartDialogBox(cvarGfxFullscreen, "Apply Video Setting");

    PGEcfgVariable& cvarGfxVSync = m_pPge->getConfigProfiles().getVars()[PureScreen::CVAR_GFX_VSYNC];
    ImGui::AlignTextToFramePadding();
    static std::string sHintGfxVSync; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintGfxVSync, cvarGfxVSync);
    ImGui::TextUnformatted("V-Sync:");
    ImGui::SameLine();
    // TODO: VSync validation should be also moved to Config::validate(), however first the optional string argument support
    // should be implemented for validate(), otherwise it looks bad we always validate everything and try set vsync just because any
    // irrelevant config got changed!
    const bool bVSyncSupported = m_pPge->getPure().getHardwareInfo().getVideo().isVSyncSupported();
    if (!bVSyncSupported)
    {
        ImGui::BeginDisabled(true);
    }
    bool bVSync = cvarGfxVSync.getAsBool();
    if (ImGui::Checkbox("##cbVSync", &bVSync))
    {
        const bool bPrevScreenLogState = getConsole().getLoggingState(m_pPge->getPure().getScreen().getLoggerModuleName());
        getConsole().SetLoggingState(m_pPge->getPure().getScreen().getLoggerModuleName(), true);
        const bool bSetVSyncRet = m_pPge->getPure().getScreen().setVSyncEnabled(bVSync);
        getConsole().SetLoggingState(m_pPge->getPure().getScreen().getLoggerModuleName(), bPrevScreenLogState);

        cvarGfxVSync.Set(bSetVSyncRet);
        if (bSetVSyncRet != bVSync)
        {
            getConsole().EOLn("ERROR: failed to set VSync to: %b, current state: %b!", bVSync, bSetVSyncRet);
        }
    }
    if (!bVSyncSupported)
    {
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextUnformatted("V-Sync is NOT supported on this hardware!");
    }

    ImGui::BeginGroup();
    {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Camera Follows:");
        ImGui::SameLine();
        // dont forget there is also 3-param version of RadioButton
        if (ImGui::RadioButton("XHair and Player", m_pPge->getConfigProfiles().getVars()[CVAR_GFX_CAM_FOLLOWS_XHAIR].getAsBool()))
        {
            m_pPge->getConfigProfiles().getVars()[CVAR_GFX_CAM_FOLLOWS_XHAIR].Set(true);
        }
        ImGui::SameLine();
        if (ImGui::RadioButton("Player Only", !m_pPge->getConfigProfiles().getVars()[CVAR_GFX_CAM_FOLLOWS_XHAIR].getAsBool()))
        {
            m_pPge->getConfigProfiles().getVars()[CVAR_GFX_CAM_FOLLOWS_XHAIR].Set(false);
        }
    }
    ImGui::EndGroup();

    PGEcfgVariable& cvarGfxCamTilt = m_pPge->getConfigProfiles().getVars()[CVAR_GFX_CAM_TILTING];
    bool bGfxCamTilting = cvarGfxCamTilt.getAsBool();
    ImGui::AlignTextToFramePadding();
    static std::string sHintGfxCamTilt; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintGfxCamTilt, cvarGfxCamTilt);
    ImGui::TextUnformatted("Camera Tilting:");
    ImGui::SameLine();
    if (ImGui::Checkbox("##cbCamTilt", &bGfxCamTilting))
    {
        cvarGfxCamTilt.Set(bGfxCamTilting);
    }

    PGEcfgVariable& cvarGfxCamRoll = m_pPge->getConfigProfiles().getVars()[CVAR_GFX_CAM_ROLLING];
    bool bGfxCamRolling = cvarGfxCamRoll.getAsBool();
    ImGui::AlignTextToFramePadding();
    static std::string sHintGfxCamRoll; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintGfxCamRoll, cvarGfxCamRoll);
    ImGui::TextUnformatted("Camera Rolling:");
    ImGui::SameLine();
    if (ImGui::Checkbox("##cbCamRoll", &bGfxCamRolling))
    {
        cvarGfxCamRoll.Set(bGfxCamRolling);
    }

    PGEcfgVariable& cvarGuiXHairIdentifiesPlayers = m_pPge->getConfigProfiles().getVars()[XHair::szCvarGuiXHairIdentifiesPlayers];
    bool bGuiXHairIdentifiesPlayers = cvarGuiXHairIdentifiesPlayers.getAsBool();
    ImGui::AlignTextToFramePadding();
    static std::string sHintGuiXHairIdentifiesPlayers; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintGuiXHairIdentifiesPlayers, cvarGuiXHairIdentifiesPlayers);
    ImGui::TextUnformatted("XHair Identifies Players:");
    ImGui::SameLine();
    if (ImGui::Checkbox("##cbGuiXHairIdentifiesPlayers", &bGuiXHairIdentifiesPlayers))
    {
        cvarGuiXHairIdentifiesPlayers.Set(bGuiXHairIdentifiesPlayers);
    }

    PGEcfgVariable& cvarGuiMinimapShow = m_pPge->getConfigProfiles().getVars()[Minimap::szCvarGuiMinimapShow];
    bool bGuiMinimapShow = cvarGuiMinimapShow.getAsBool();
    ImGui::AlignTextToFramePadding();
    static std::string sHintGuiMinimapShow; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintGuiMinimapShow, cvarGuiMinimapShow);
    ImGui::TextUnformatted("Show Minimap:");
    ImGui::SameLine();
    if (ImGui::Checkbox("##cbGuiMinimapShow", &bGuiMinimapShow))
    {
        cvarGuiMinimapShow.Set(bGuiMinimapShow);
    }

    PGEcfgVariable& cvarGuiMinimapTransparent = m_pPge->getConfigProfiles().getVars()[Minimap::szCvarGuiMinimapTransparent];
    bool bGuiMinimapTransparent = cvarGuiMinimapTransparent.getAsBool();
    ImGui::AlignTextToFramePadding();
    static std::string sHintGuiMinimapTransparent; // static so it is built up by addHintToItemByCVar() only once
    addHintToItemByCVar(sHintGuiMinimapTransparent, cvarGuiMinimapTransparent);
    ImGui::TextUnformatted("Minimap Transparency:");
    ImGui::SameLine();
    if (ImGui::Checkbox("##cbGuiMinimapTransparent", &bGuiMinimapTransparent))
    {
        cvarGuiMinimapTransparent.Set(bGuiMinimapTransparent);
    }

    PGEcfgVariable& cvarGfxSmokeAmount = m_pPge->getConfigProfiles().getVars()[Smoke::szCVarGfxSmokeAmount];
    ImGui::TextUnformatted("Smoke Amount:");
    ImGui::SameLine();
    ImGui::PushItemWidth(100);
    int nSmokeEnumAsInt = static_cast<int>(Smoke::enumFromSmokeAmountString(cvarGfxSmokeAmount.getAsString().c_str()));
    if (ImGui::SliderInt(
        "##sliderSmokeAmount", &nSmokeEnumAsInt, 0, Smoke::validSmokeConfigAmountStringValues.size() - 1, Smoke::validSmokeConfigAmountStringValues[nSmokeEnumAsInt], ImGuiSliderFlags_NoInput))
    {
        assert(nSmokeEnumAsInt >= 0);
        assert(nSmokeEnumAsInt < static_cast<int>(Smoke::validSmokeConfigAmountStringValues.size()));
        cvarGfxSmokeAmount.Set(Smoke::validSmokeConfigAmountStringValues[nSmokeEnumAsInt]);
    }
    ImGui::PopItemWidth();
} // drawTabMiscSettings()

void proofps_dd::GUI::showConfigApplyAndRestartDialogBox(PGEcfgVariable& cvar, const std::string& sPopupId /* must be unique! */)
{
    // it is very important: sPopupId must be unique because otherwise we won't exactly know for which setting we
    // are opening popup for, and clicking on Cancel button will most probably flip the wrong CVAR!

    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal(sPopupId.c_str(), NULL, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("The game will restart now to apply the new configuration.");

        if (ImGui::Button("OK", ImVec2(120, 0)))
        {
            getConsole().OLn("Initiating game restart to apply new settings ...");
            if (!m_pPge->getConfigProfiles().writeConfiguration())
            {
                getConsole().EOLn("ERROR: failed to save current config profile!");
            }
            m_pPge->setCookie(1); // this will force loop in WinMain() to restart the game with engine reinit
            m_currentMenuInMainMenu = MainMenuState::Exiting;
            m_pPge->getPure().getWindow().Close();
            ImGui::CloseCurrentPopup();
        }

        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0)))
        {
            // flip the config that we proactively flipped earlier in checkbox handler
            cvar.Set( !cvar.getAsBool() );
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void proofps_dd::GUI::drawSettingsMenu(const float& fRemainingSpaceY)
{
    // fContentHeight is now calculated manually, in future it should be calculated somehow automatically by pre-defining abstract elements
    constexpr float fContentHeight = 300.f;
    const float fContentStartY = calcContentStartY(fContentHeight, fRemainingSpaceY);

    ImGui::SetCursorPos(ImVec2(20, fContentStartY));
    ImGui::TextUnformatted("[  S E T T I N G S  ]");

    ImGui::Separator();
    ImGui::Indent();

    if (ImGui::BeginTabBar("SettingsTabBar", ImGuiTabBarFlags_None | ImGuiTabBarFlags_NoCloseWithMiddleMouseButton))
    {
        if (ImGui::BeginTabItem("Weapon Handling"))
        {
            drawTabWeaponSettings();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Miscellaneous"))
        {
            drawTabMiscSettings();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::Separator();

    if (ImGui::Button("< BACK"))
    {
        // since there is nothing in validate() relevant to this settings page, dont trigger it for now ... later I will move V-Sync
        // validation to there too, then it will make sense to invoke it here!
        //m_pConfig->validate();
        if (!m_pPge->getConfigProfiles().writeConfiguration())
        {
            getConsole().EOLn("ERROR: failed to save current config profile!");
        }
        m_currentMenuInMainMenu = MainMenuState::Main;
    }

    ImGui::Unindent();
} // drawSettingsMenu

void proofps_dd::GUI::drawTab_AboutMenu_GeneralInfo()
{
    const std::string sGameTitle = std::string(proofps_dd::GAME_NAME) + ": a 2.5d multiplayer platform shooter game.";
    ImGui::TextUnformatted(sGameTitle.c_str());

    ImGui::TextUnformatted("");
    const std::string sVersion = std::string("Version ") + proofps_dd::GAME_VERSION;
    ImGui::TextUnformatted(sVersion.c_str());
    ImGui::SameLine();
    constexpr char* const szGameGithubPageUrl = "https://github.com/proof88/PRooFPS-dd";
    if (ImGui::TextHyperLink("[visit github]", true))
    {
        browseToUrl(szGameGithubPageUrl, true /* ask for confirmation */);
    }
    browseOpenDialogHandler(szGameGithubPageUrl);

    // Expecting NDEBUG to be reliable: https://man7.org/linux/man-pages/man3/assert.3.html
#ifdef NDEBUG
    const std::string sBuildType = "Release";
#else
    const std::string sBuildType = "Debug";
#endif   
    const std::string sBuild = sBuildType + " build (" + __DATE__ + " @ " + __TIME__ + ")";
    ImGui::TextUnformatted(sBuild.c_str());
    
    ImGui::TextUnformatted("");
    ImGui::TextUnformatted("Made by West Whiskhyll Entertainment");
    ImGui::SameLine();
    constexpr char* const szFacebookPageUrl = "https://www.facebook.com/whiskhyll";
    if (ImGui::TextHyperLink("[follow on facebook]", true))
    {
        browseToUrl(szFacebookPageUrl, true /* ask for confirmation */);
    }
    browseOpenDialogHandler(szFacebookPageUrl);

    ImGui::TextUnformatted("");
    const std::string sEngineInfo = std::string("Powered by PGE ") + PGE::getVersionString();
    ImGui::TextUnformatted(sEngineInfo.c_str());

    constexpr char* const szLicenseUrl = "https://github.com/proof88/PGE/blob/master/LICENSE";
    if (ImGui::TextHyperLink("Licensed under GNU LGPL-3.0 License", true))
    {
        browseToUrl(szLicenseUrl, true /* ask for confirmation */);
    }
    browseOpenDialogHandler(szLicenseUrl);

    constexpr char* const szPgeGithubUrl = "https://github.com/proof88/PGE";
    // intentionally NOT "[visit github]" because we already have 1 such above, and
    // having 2 hyperlink with same id will cause the latter one to not work properly.
    if (ImGui::TextHyperLink("[visit on github]", true))
    {
        browseToUrl(szPgeGithubUrl, true /* ask for confirmation */);
    }
    browseOpenDialogHandler(szPgeGithubUrl);

    ImGui::TextUnformatted("");
    ImGui::TextUnformatted("This program comes with ABSOLUTELY NO WARRANTY.");
    ImGui::TextWrapped("This is free software, and you are welcome to redistribute it under certain conditions.");
    ImGui::TextUnformatted("Read the License for details.");
}

void proofps_dd::GUI::drawTab_AboutMenu_VersionHistory(const float& fContentHeightLeft)
{
    /* when ran by a user as a released version, it will be historyFilename1, but
       when ran from dev directory, it will be historyFilename2.
       This way, it is always up-to-date with the github wiki version, no double-edit needed. */

    static constexpr char* const historyFilename1 = "HISTORY.md";
    static constexpr char* const historyFilename2 = "../HISTORY.md";

    const char* const historyFilename =
        PFL::fileExists(historyFilename1) ? historyFilename1 :
        (PFL::fileExists(historyFilename2) ? historyFilename2 : nullptr);

    if (!historyFilename)
    {
        // avoid flooding, since we are in a loop (being continuously called back by main menu draw logic)
        static bool bFileExistsErrorReported = false;
        if (!bFileExistsErrorReported)
        {
            getConsole().EOLn("GUI::%s(): missing HISTORY.md!", __func__);
            bFileExistsErrorReported = true;
        }
        return;
    }

    // make sure we load the file only once, since we are in a loop (being continuously called back by main menu draw logic)
    static std::string sFileContent{};
    static bool bFileLoaded = false;
    static bool bFileReadErrorReported = false;

    try
    {
        if (!bFileLoaded)
        {
            if (!bFileReadErrorReported)
            {
                const uintmax_t nFilesize = std::filesystem::file_size(historyFilename);
                if (nFilesize > 1024ull * 1024)
                {
                    // nonsense filesize, HISTORY.md should never be over 1 MiB
                    getConsole().EOLn("GUI::%s(): nonsense file size!", __func__);
                    bFileReadErrorReported = true;
                    return;
                }
                // fileSize + 1 to make sure we have terminating null char at the end even if for any reason
                // we really use all our reserved buffer (which is unlikely though due to trimming but
                // without this the code would be bad)
                sFileContent.reserve(static_cast<size_t>(nFilesize + 1));
                sFileContent = "";
                std::ifstream inFileStream(historyFilename);
                if (!inFileStream.good())
                {
                    getConsole().EOLn("GUI::%s(): failed to open file stream!", __func__);
                    bFileReadErrorReported = true;
                    return;
                }
                constexpr std::streamsize nLineBuffSize = 1024;
                char cLine[nLineBuffSize];
                while (!inFileStream.eof() && !inFileStream.bad())
                {
                    inFileStream.getline(cLine, nLineBuffSize);
                    // TODO: we should finally have a strClr() version for std::string
                    PFL::strClrLeads(cLine);
                    sFileContent += cLine;
                    sFileContent += '\n';
                }
                bFileLoaded = !inFileStream.bad() && inFileStream.eof();
                if (!bFileLoaded)
                {
                    getConsole().EOLn("GUI::%s(): failed to stream in the file!", __func__);
                    bFileReadErrorReported = true;
                    sFileContent = "";
                    return;
                }
            }
        }
        if (bFileLoaded && !bFileReadErrorReported)
        {
            // for newer version: ImGui::BeginChild("ChildR", ImVec2(0, 260), ImGuiChildFlags_Borders, ImGuiWindowFlags_None);
            ImGui::BeginChild("ScrollFrameVersions", ImVec2(0, fContentHeightLeft), true, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
            {
                ImGuiRenderMarkdown(sFileContent);
            }
            ImGui::EndChild();
        }
    }
    catch (const std::exception& e)
    {
        // avoid flooding, since we are in a loop (being continuously called back by main menu draw logic)
        if (!bFileReadErrorReported)
        {
            getConsole().EOLn("GUI::%s(): exception: %s", __func__, e.what());
            bFileReadErrorReported = true;
        }
    }
}

void proofps_dd::GUI::drawTab_AboutMenu_License(const float& fContentHeightLeft)
{
    /* when ran by a user as a released version, it will be licenseFilename1, but
       when ran from dev directory, it will be licenseFilename2.
       This way, it is always up-to-date with the github wiki version, no double-edit needed. */

    static constexpr char* const licenseFilename1 = "LICENSE";
    static constexpr char* const licenseFilename2 = "../LICENSE";

    const char* const licenseFilename =
        PFL::fileExists(licenseFilename1) ? licenseFilename1 :
        (PFL::fileExists(licenseFilename2) ? licenseFilename2 : nullptr);

    if (!licenseFilename)
    {
        // avoid flooding, since we are in a loop (being continuously called back by main menu draw logic)
        static bool bFileExistsErrorReported = false;
        if (!bFileExistsErrorReported)
        {
            getConsole().EOLn("GUI::%s(): missing LICENSE file!", __func__);
            bFileExistsErrorReported = true;
        }
        return;
    }

    // make sure we load the file only once, since we are in a loop (being continuously called back by main menu draw logic)
    //static std::string sFileContent{};
    static std::vector<std::string> sFileContent{};
    static int nLineCount = 0;
    static bool bFileLoaded = false;
    static bool bFileReadErrorReported = false;

    try
    {
        if (!bFileLoaded)
        {
            if (!bFileReadErrorReported)
            {
                const uintmax_t nFilesize = std::filesystem::file_size(licenseFilename);
                if (nFilesize > 1024ull * 1024)
                {
                    // nonsense filesize, LICENSE should never be over 1 MiB
                    getConsole().EOLn("GUI::%s(): nonsense file size!", __func__);
                    bFileReadErrorReported = true;
                    return;
                }
                // We could simply load the file like this, however we need to stick to
                // line-by-line reading, to be able to hand over the lines separately
                // to ImGuiListClipper, because with ImGui::TextWrapped() I have
                // overflow as explained below. 
                //    fileSize + 1 to make sure we have terminating null char at the end
                //   sFileContent.resize(static_cast<size_t>(nFilesize + 1));
                //   std::ifstream inFileStream(licenseFilename);
                //   if (!inFileStream.good())
                //   {
                //       getConsole().EOLn("GUI::%s(): failed to open file stream!", __func__);
                //       bFileReadErrorReported = true;
                //       return;
                //   }
                //   inFileStream.read(&sFileContent[0], static_cast<std::streamsize>(nFilesize));
                //   bFileLoaded = !inFileStream.bad() && inFileStream.eof();
                std::ifstream inFileStream(licenseFilename);
                if (!inFileStream.good())
                {
                    getConsole().EOLn("GUI::%s(): failed to open file stream!", __func__);
                    bFileReadErrorReported = true;
                    return;
                }
                constexpr std::streamsize nLineBuffSize = 1024;
                char cLine[nLineBuffSize];
                while (!inFileStream.eof() && !inFileStream.bad())
                {
                    inFileStream.getline(cLine, nLineBuffSize);
                    // TODO: we should finally have a strClr() version for std::string
                    PFL::strClrLeads(cLine);
                    sFileContent.push_back(cLine);
                    sFileContent.back() += '\n';
                    nLineCount++;
                }
                bFileLoaded = !inFileStream.bad() && inFileStream.eof();
                if (!bFileLoaded)
                {
                    getConsole().EOLn("GUI::%s(): failed to stream in the file!", __func__);
                    bFileReadErrorReported = true;
                    sFileContent.clear();
                    return;
                }
            }
        }
        if (bFileLoaded && !bFileReadErrorReported)
        {
            // for newer version: ImGui::BeginChild("ChildR", ImVec2(0, 260), ImGuiChildFlags_Borders, ImGuiWindowFlags_None);
            ImGui::BeginChild("ScrollFrameLicense", ImVec2(0, fContentHeightLeft), true, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
            {
                // with TextWrapped, casting to smaller type exception happens in ImFont::RenderText() due to ImDrawIdx overflow.
                // Technically there are 2 ways to overcome this limitation (see ImDrawIdx comments) but for now I rather not change ImGui
                // config only to workaround this, instead I'm using ImGuiListClipper + many Text calls.
                //ImGui::TextWrapped("%s", sFileContent.c_str());

                ImGui::PushFont(m_pFontMarkdownDefault);
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
                {
                    ImGuiListClipper clipper;
                    clipper.Begin(nLineCount);
                    while (clipper.Step())
                    {
                        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
                        {
                            ImGui::TextWrapped("%s", sFileContent[i].c_str());
                        }
                    }
                }
                ImGui::PopStyleVar();
                ImGui::PopFont();
            }
            ImGui::EndChild();
        }
    }
    catch (const std::exception& e)
    {
        // avoid flooding, since we are in a loop (being continuously called back by main menu draw logic)
        if (!bFileReadErrorReported)
        {
            getConsole().EOLn("GUI::%s(): exception: %s", __func__, e.what());
            bFileReadErrorReported = true;
        }
    }
}

void proofps_dd::GUI::drawTab_AboutMenu_3rdPartyAssets(const float& fContentHeightLeft)
{
    // TODO: RFR: same as drawTab_AboutMenu_VersionHistory(), shall be extracted into class

    /* when ran by a user as a released version, it will be historyFilename1, but
       when ran from dev directory, it will be historyFilename2.
       This way, it is always up-to-date with the github wiki version, no double-edit needed. */

    static constexpr char* const assetsFilename1 = "THIRD-PARTY.md";
    static constexpr char* const assetsFilename2 = "../THIRD-PARTY.md";

    const char* const assetsFilename =
        PFL::fileExists(assetsFilename1) ? assetsFilename1 :
        (PFL::fileExists(assetsFilename2) ? assetsFilename2 : nullptr);

    if (!assetsFilename)
    {
        // avoid flooding, since we are in a loop (being continuously called back by main menu draw logic)
        static bool bFileExistsErrorReported = false;
        if (!bFileExistsErrorReported)
        {
            getConsole().EOLn("GUI::%s(): missing THIRD-PARTY.md!", __func__);
            bFileExistsErrorReported = true;
        }
        return;
    }

    // make sure we load the file only once, since we are in a loop (being continuously called back by main menu draw logic)
    static std::string sFileContent{};
    static bool bFileLoaded = false;
    static bool bFileReadErrorReported = false;

    try
    {
        if (!bFileLoaded)
        {
            if (!bFileReadErrorReported)
            {
                const uintmax_t nFilesize = std::filesystem::file_size(assetsFilename);
                if (nFilesize > 1024ull * 1024)
                {
                    // nonsense filesize, THIRD-PARTY.md should never be over 1 MiB
                    getConsole().EOLn("GUI::%s(): nonsense file size!", __func__);
                    bFileReadErrorReported = true;
                    return;
                }
                // fileSize + 1 to make sure we have terminating null char at the end even if for any reason
                // we really use all our reserved buffer (which is unlikely though due to trimming but
                // without this the code would be bad)
                sFileContent.reserve(static_cast<size_t>(nFilesize + 1));
                sFileContent = "";
                std::ifstream inFileStream(assetsFilename);
                if (!inFileStream.good())
                {
                    getConsole().EOLn("GUI::%s(): failed to open file stream!", __func__);
                    bFileReadErrorReported = true;
                    return;
                }
                constexpr std::streamsize nLineBuffSize = 1024;
                char cLine[nLineBuffSize];
                while (!inFileStream.eof() && !inFileStream.bad())
                {
                    inFileStream.getline(cLine, nLineBuffSize);
                    // TODO: we should finally have a strClr() version for std::string
                    PFL::strClrLeads(cLine);
                    sFileContent += cLine;
                    sFileContent += '\n';
                }
                bFileLoaded = !inFileStream.bad() && inFileStream.eof();
                if (!bFileLoaded)
                {
                    getConsole().EOLn("GUI::%s(): failed to stream in the file!", __func__);
                    bFileReadErrorReported = true;
                    sFileContent = "";
                    return;
                }
            }
        }
        if (bFileLoaded && !bFileReadErrorReported)
        {
            // for newer version: ImGui::BeginChild("ChildR", ImVec2(0, 260), ImGuiChildFlags_Borders, ImGuiWindowFlags_None);
            ImGui::BeginChild("ScrollFrameAssets", ImVec2(0, fContentHeightLeft), true, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
            {
                ImGuiRenderMarkdown(sFileContent);
            }
            ImGui::EndChild();
        }
    }
    catch (const std::exception& e)
    {
        // avoid flooding, since we are in a loop (being continuously called back by main menu draw logic)
        if (!bFileReadErrorReported)
        {
            getConsole().EOLn("GUI::%s(): exception: %s", __func__, e.what());
            bFileReadErrorReported = true;
        }
    }
}

void proofps_dd::GUI::drawAboutMenu(const float& fRemainingSpaceY)
{
    // fContentHeight is now calculated manually, in future it should be calculated somehow automatically by pre-defining abstract elements
    constexpr float fContentHeight = 420.f;
    const float fContentStartY = calcContentStartY(fContentHeight, fRemainingSpaceY);

    ImGui::SetCursorPos(ImVec2(20, fContentStartY));
    ImGui::TextUnformatted("[  A B O U T  ]");

    ImGui::Separator();
    ImGui::Indent();

    if (ImGui::BeginTabBar("AboutTabBar", ImGuiTabBarFlags_None | ImGuiTabBarFlags_NoCloseWithMiddleMouseButton))
    {
        const float fContentHeightLeft = fContentHeight - (ImGui::GetCursorPosY() - fContentStartY);
        if (ImGui::BeginTabItem("General Info"))
        {
            drawTab_AboutMenu_GeneralInfo();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Version History"))
        {
            drawTab_AboutMenu_VersionHistory(fContentHeightLeft + 100);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("License"))
        {
            drawTab_AboutMenu_License(fContentHeightLeft + 100);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("3rd Party Assets"))
        {
            drawTab_AboutMenu_3rdPartyAssets(fContentHeightLeft + 100);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::Separator();

    if (ImGui::Button("< BACK"))
    {
        m_currentMenuInMainMenu = MainMenuState::Main;
    }

    ImGui::Unindent();
} // drawAboutMenu()

void proofps_dd::GUI::drawWindowForMainMenu()
{
    m_pPge->getPure().getWindow().SetCursorVisible(true);

    // Dear ImGui coordinates are the same as OS desktop/native coordinates which means that operating with ImGui::GetMainViewport() is
    // different than operating with getPure().getCamera().getViewport():
    // - PURE 2D viewport (0,0) is the CENTER, and positive Y goes UPWARDS from CENTER;
    // - Dear ImGui viewport (0,0) is the TOP LEFT, and positive Y goes DOWNWARDS from the TOP.
    const ImGuiViewport* const main_viewport = ImGui::GetMainViewport();
    const float fLogoImgHeight = m_pObjLoadingScreenLogoImg->getSizeVec().getY();
    constexpr float fMenuWndWidth = 500.f; // just put here the widest submenu's required width
    constexpr float fWAforV28TooTallSettingsMenu = 50.f;
    const float fMenuWndHeight = main_viewport->WorkSize.y - fLogoImgHeight + fWAforV28TooTallSettingsMenu;
    ImGui::SetNextWindowPos(ImVec2(main_viewport->WorkSize.x / 2 - fMenuWndWidth / 2, fLogoImgHeight - fWAforV28TooTallSettingsMenu), ImGuiCond_Appearing);
    ImGui::SetNextWindowSize(ImVec2(fMenuWndWidth, fMenuWndHeight), ImGuiCond_Appearing);

    ImGui::Begin("WndMainMenu", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
    {
        switch (m_currentMenuInMainMenu)
        {
        case MainMenuState::CreateGame:
            drawCreateGameMenu(fMenuWndHeight);
            break;
        case MainMenuState::JoinGame:
            drawJoinGameMenu(fMenuWndHeight);
            break;
        case MainMenuState::Settings:
            drawSettingsMenu(fMenuWndHeight);
            break;
        case MainMenuState::About:
            drawAboutMenu(fMenuWndHeight);
            break;
        case MainMenuState::Main:
            drawMainMenu(fMenuWndHeight);
            break;
        default:
            /* MainMenuState::None or MainMenuState::Exiting */
            break;
        }

    }
    ImGui::End();
}

/**
* @param itCurrentPlayer Might be invalid if for any reason the current player is not in m_pMapPlayers.
*                        For example, when we have just connected to the server and it not yet sent all player bringup messages to us.
*/
void proofps_dd::GUI::drawInGameWelcomeTeamSelectSpectatorMenu(
    const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer)
{
    assert(m_pPge);

    m_pPge->getPure().getWindow().SetCursorVisible(true);

    constexpr float fWindowWidthDesired = 300.f;
    // would be good to have this value saved in the class, but for now I'm just copy-pasting it from GUI::initialize():
    const float fScalingFactor = m_pPge->getPure().getWindow().getClientHeight() / 768.f;
    const char* const szWindowTitle = GameMode::getGameMode()->isTeamBasedGame() ? "Team Selection" : "Welcome!";
    const float fWindowWidthMinPixels = ImGui::CalcTextSize(szWindowTitle).x + 2 * ImGui::GetStyle().WindowPadding.x;
    const float fWindowWidth = std::max(fWindowWidthDesired * fScalingFactor, fWindowWidthMinPixels);
    
    const float fButtonWidthMinPixels = ImGui::CalcTextSize("JOIN TEAM (X)").x + 2 * ImGui::GetStyle().FramePadding.x;
    const float fButtonHeightMinPixels = m_fFontSizePxHudGeneralScaled + 2 * ImGui::GetStyle().FramePadding.y;
    const float fBtnWidth = fButtonWidthMinPixels + 30.f;
    const float fBtnHeight = fButtonHeightMinPixels + 10.f;

    constexpr int nTextRows = 6;  /* 2 x (window title on top + extra text above buttons + notice text at bottom) */
    const int nButtonRows = GameMode::getGameMode()->isTeamBasedGame() ? 4 : 3;
    const float fContentHeight =
        m_fFontSizePxHudGeneralScaled * nTextRows +
        nButtonRows * fBtnHeight +
        (nTextRows + nButtonRows - 1) * ImGui::GetStyle().ItemSpacing.y;
    const float fWindowHeight = fContentHeight + 2 * ImGui::GetStyle().WindowPadding.y;

    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(
        ImVec2(fWindowWidth, fWindowHeight),
        ImGuiCond_Appearing /* set size upon opening window (instead of ImGuiCond_FirstUseEver or ImGuiCond_Once) since we are changing height per game mode */);

    // for now we decide in-game menu transparency based on minimap transparency setting
    const float fPopupBgAlpha =
        m_pPge->getConfigProfiles().getVars()[Minimap::szCvarGuiMinimapTransparent].getAsBool() ? 0.8f : 1.f;
    ImGuiStyle& style = ImGui::GetStyle();
    const auto prevPopupBgColor = style.Colors[ImGuiCol_PopupBg];
    style.Colors[ImGuiCol_PopupBg] = ImVec4(prevPopupBgColor.x, prevPopupBgColor.y, prevPopupBgColor.z, fPopupBgAlpha);

    // we always open the popup here, that is why we are in this function afterall!
    // We would not need this if we were using the regular BeginWindow() stuff, but we want to use this popup/modal window functionality of
    // Dear ImGui so GUI input is restricted to this window, and auto-dim of background is also applied which is nice!
    // Also, OpenPopup() / EndPopup() / CloseCurrentPopup() are explicitly invoked so Dear ImGui can maintain its internal window hierarchy properly.
    constexpr char* const szWindowMenuName = "##WndInGameTeamSelectMenu";
    if (!ImGui::IsPopupOpen(szWindowMenuName))
    {
        ImGui::OpenPopup(szWindowMenuName);
    }
     
    if (ImGui::BeginPopupModal(szWindowMenuName, NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
    {
        drawText(ImGui::GetCursorPosX(), ImGui::GetCursorPosY(), szWindowTitle);

        assert(m_pMapPlayers);
        if (itCurrentPlayer == m_pMapPlayers->end())
        {
            drawText(
                ImGui::GetCursorPosX(),
                ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled,
                "Waiting for player data ...");
        }
        else
        {
            Player& currentPlayer = itCurrentPlayer->second;
            if (GameMode::getGameMode()->isTeamBasedGame())
            {
                if (currentPlayer.getTeamId() == 0u)
                {
                    drawText(
                        ImGui::GetCursorPosX(),
                        ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled,
                        "You are not in any team.");
                }
                else
                {
                    if (currentPlayer.isInSpectatorMode())
                    {
                        drawText(
                            ImGui::GetCursorPosX(),
                            ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled,
                            "You were in Team " + std::to_string(currentPlayer.getTeamId()) + ".");
                    }
                    else
                    {
                        drawText(
                            ImGui::GetCursorPosX(),
                            ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled,
                            "You are in Team " + std::to_string(currentPlayer.getTeamId()) + ".");
                    }
                }
            }
            else
            {
                drawText(
                    ImGui::GetCursorPosX(),
                    ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled,
                    "No team selection in this session.");
            }

            bool bCloseThisPopup = false;
            bool bToggleSpectatorMode = false;
            unsigned int iTeamSelected = 0;
            
            ImGui::SetCursorPos(ImVec2(fWindowWidth / 2 - fBtnWidth / 2, ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled));
            if (GameMode::getGameMode()->isTeamBasedGame())
            {
                ImGui::PushStyleColor(ImGuiCol_Text, GUI::getImVec4fromPureColor(TeamDeathMatchMode::getTeamColor(1)));
                const char* const szTeam1BtnCaption =
                    (currentPlayer.getTeamId() == 1u) ?
                    "KEEP TEAM (1)" : "JOIN TEAM (1)";
                // In case of buttons, remove size argument (ImVec2) to auto-resize.
                if (ImGui::Button(szTeam1BtnCaption, ImVec2(fBtnWidth, fBtnHeight)) ||
                    ImGui::IsKeyPressed(ImGuiKey_1))
                {
                    iTeamSelected = 1;  // implicit bToggleSpectatorMode
                }
                ImGui::PopStyleColor();

                ImGui::PushStyleColor(ImGuiCol_Text, GUI::getImVec4fromPureColor(TeamDeathMatchMode::getTeamColor(2)));
                ImGui::SetCursorPos(ImVec2(fWindowWidth / 2 - fBtnWidth / 2, ImGui::GetCursorPosY()));
                const char* const szTeam2BtnCaption =
                    (currentPlayer.getTeamId() == 2u) ?
                    "KEEP TEAM (2)" : "JOIN TEAM (2)";
                if (ImGui::Button(szTeam2BtnCaption, ImVec2(fBtnWidth, fBtnHeight)) ||
                    ImGui::IsKeyPressed(ImGuiKey_2))
                {
                    iTeamSelected = 2;  // implicit bToggleSpectatorMode
                }
                ImGui::PopStyleColor();
            }
            else
            {
                if (currentPlayer.isInSpectatorMode())
                {
                    if (ImGui::Button("(J)OIN GAME", ImVec2(fBtnWidth, fBtnHeight)) ||
                        ImGui::IsKeyPressed(ImGuiKey_J))
                    {
                        bToggleSpectatorMode = true;
                    }
                }
                else
                {
                    if (ImGui::Button("(C)ONTINUE", ImVec2(fBtnWidth, fBtnHeight)) ||
                        ImGui::IsKeyPressed(ImGuiKey_C))
                    {
                        bCloseThisPopup = true;
                    }
                }
            } // end join/continue buttons
            
            ImGui::SetCursorPos(ImVec2(fWindowWidth / 2 - fBtnWidth / 2, ImGui::GetCursorPosY()));
            if (ImGui::Button("(S)PECTATOR", ImVec2(fBtnWidth, fBtnHeight)) ||
                ImGui::IsKeyPressed(ImGuiKey_S))
            {
                bCloseThisPopup = true;
                hideGameObjectives();
                if (!currentPlayer.isInSpectatorMode())
                {
                    bToggleSpectatorMode = true;
                }
            }
            
            if ((iTeamSelected != 0) || bToggleSpectatorMode)
            {
                bCloseThisPopup = true;

                pge_network::PgePacket pktUserInGameMenuCmd;
                // it is easier to early return here in case of initPkt() failure so we do it here!
                if (!proofps_dd::MsgUserInGameMenuCmd::initPkt(pktUserInGameMenuCmd, static_cast<int>(InGameMenuState::Welcome_TeamSelect_Spectator)))
                {
                    getConsole().EOLn("GUI::%s(): initPkt() FAILED at line %d!", __func__, __LINE__);
                    assert(false);
                    // remember: do not return, let the entire function finish as planned with EndPopup() and prev color reset stuff!
                }
                else
                {
                    if (iTeamSelected != 0)
                    {
                        // send team change pkt only if selected team is really different than what player already belongs to, or
                        // if we are spectating because exiting spectator mode can be done only by selecting a team explicitly, and
                        // in spectator mode it can obviously happen we select the same team we have already been in.
                        if (currentPlayer.isInSpectatorMode() || (currentPlayer.getTeamId() != iTeamSelected))
                        {
                            // sending selected team id to server automatically exits spectator mode for this player
                            proofps_dd::MsgUserInGameMenuCmd::setSelectedTeamId(pktUserInGameMenuCmd, iTeamSelected);
                            // Instead of using sendToServer() of getClient() or inject() of getServer() instances, we use the send() of
                            // their common interface which always points to the initialized instance, which is either client or server.
                            // Btw send() in case of server instance and server as target is implemented as an inject() as of May 2023 (and Jan 2025 :)).
                            m_pPge->getNetwork().getServerClientInstance()->send(pktUserInGameMenuCmd);
                        }
                    }
                    else /* bToggleSpectatorMode is true */
                    {
                        // exiting spectator mode can be done with team selection only in team-based games, and anytime in non-team-based games.
                        proofps_dd::MsgUserInGameMenuCmd::toggleSpectatorMode(pktUserInGameMenuCmd);
                        m_pPge->getNetwork().getServerClientInstance()->send(pktUserInGameMenuCmd);
                    }
                }
                hideGameObjectives();
            }

            ImGui::SetCursorPos(ImVec2(fWindowWidth / 2 - fBtnWidth / 2, ImGui::GetCursorPosY()));
            if (ImGui::Button("(V)IEW TEAMS", ImVec2(fBtnWidth, fBtnHeight)) ||
                ImGui::IsKeyPressed(ImGuiKey_V))
            {
                bCloseThisPopup = true;
                showGameObjectives(); // will start showing frag table in next frame
            }

            static const std::string sTeamSelectNotice =
                std::string("Key '") + GAME_INPUT_KEY_MENU_TEAMSELECTION + "' toggles this window.";
            drawText(
                ImGui::GetCursorPosX(),
                ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled,
                sTeamSelectNotice);

            if (bCloseThisPopup)
            {
                ImGui::CloseCurrentPopup();
                showHideInGameTeamSelectMenu();  // since it is true now, will flip it to false
                // remember: do not return, let the entire function finish as planned with EndPopup() and prev color reset stuff!
            }
        }

        ImGui::EndPopup();
    } // BeginPopupModal()

    style.Colors[ImGuiCol_PopupBg] = prevPopupBgColor;
} // drawInGameWelcomeTeamSelectSpectatorMenu()

void proofps_dd::GUI::drawInGameServerAdminMenu()
{
    assert(m_pPge);
    assert(m_pMaps);

    m_pPge->getPure().getWindow().SetCursorVisible(true);

    constexpr char* const szWindowTitle = "Server Admin";

    constexpr float fWindowWidthDesired = 300.f;
    // would be good to have this value saved in the class, but for now I'm just copy-pasting it from GUI::initialize():
    const float fScalingFactor = m_pPge->getPure().getWindow().getClientHeight() / 768.f;
    const float fWindowWidthMinPixels = ImGui::CalcTextSize(szWindowTitle).x + 2 * ImGui::GetStyle().WindowPadding.x;
    const float fWindowWidth = std::max(fWindowWidthDesired * fScalingFactor, fWindowWidthMinPixels);

    const float fButtonWidthMinPixels = ImGui::CalcTextSize("SOFT (R)ESTART").x + 2 * ImGui::GetStyle().FramePadding.x;
    const float fButtonHeightMinPixels = m_fFontSizePxHudGeneralScaled + 2 * ImGui::GetStyle().FramePadding.y;
    const float fBtnWidth = fButtonWidthMinPixels + 30.f;
    const float fBtnHeight = fButtonHeightMinPixels + 10.f;

    constexpr int nTextRows = 4; /* 2 x (window title on top + notice text at bottom) */
    constexpr int nButtonRows = 3;
    const float fContentHeight =
        m_fFontSizePxHudGeneralScaled * nTextRows +
        nButtonRows * fBtnHeight +
        (nTextRows + nButtonRows - 1) * ImGui::GetStyle().ItemSpacing.y;
    const float fWindowHeight = fContentHeight + 2 * ImGui::GetStyle().WindowPadding.y;

    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(fWindowWidth, fWindowHeight), ImGuiCond_Appearing);

    // for now we decide in-game menu transparency based on minimap transparency setting
    const float fPopupBgAlpha =
        m_pPge->getConfigProfiles().getVars()[Minimap::szCvarGuiMinimapTransparent].getAsBool() ? 0.8f : 1.f;
    ImGuiStyle& style = ImGui::GetStyle();
    const auto prevPopupBgColor = style.Colors[ImGuiCol_PopupBg];
    style.Colors[ImGuiCol_PopupBg] = ImVec4(prevPopupBgColor.x, prevPopupBgColor.y, prevPopupBgColor.z, fPopupBgAlpha);

    // we always open the popup here, that is why we are in this function afterall!
    // We would not need this if we were using the regular BeginWindow() stuff, but we want to use this popup/modal window functionality of
    // Dear ImGui so GUI input is restricted to this window, and auto-dim of background is also applied which is nice!
    // Also, OpenPopup() / EndPopup() / CloseCurrentPopup() are explicitly invoked so Dear ImGui can maintain its internal window hierarchy properly.
    constexpr char* const szWindowMenuName = "##WndInGameServerAdminMenu";
    if (!ImGui::IsPopupOpen(szWindowMenuName))
    {
        ImGui::OpenPopup(szWindowMenuName);
    }

    if (ImGui::BeginPopupModal(szWindowMenuName, NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
    {
        drawText(ImGui::GetCursorPosX(), ImGui::GetCursorPosY(), szWindowTitle);

        bool bCloseThisPopup = false;

        ImGui::SetCursorPos(ImVec2(fWindowWidth / 2 - fBtnWidth / 2, ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled));
        // In case of buttons, remove size argument (ImVec2) to auto-resize.
        if (ImGui::Button("SOFT (R)ESTART", ImVec2(fBtnWidth, fBtnHeight)) || ImGui::IsKeyPressed(ImGuiKey_R))
        {
            bCloseThisPopup = true;
            assert(m_cbServerSoftRestartGame);
            m_cbServerSoftRestartGame();
        }

        ImGui::SetCursorPos(ImVec2(fWindowWidth / 2 - fBtnWidth / 2, ImGui::GetCursorPosY()));
        // In case of buttons, remove size argument (ImVec2) to auto-resize.
        if (ImGui::Button("H(A)RD RESTART", ImVec2(fBtnWidth, fBtnHeight)) || ImGui::IsKeyPressed(ImGuiKey_A))
        {
            bCloseThisPopup = true;
            assert(m_cbServerHardRestartGame);
            m_cbServerHardRestartGame();
        }

        ImGui::SetCursorPos(ImVec2(fWindowWidth / 2 - fBtnWidth / 2, ImGui::GetCursorPosY()));
        // In case of buttons, remove size argument (ImVec2) to auto-resize.
        if (ImGui::Button("(N)EXT MAP", ImVec2(fBtnWidth, fBtnHeight)) || ImGui::IsKeyPressed(ImGuiKey_N))
        {
            bCloseThisPopup = true;

            if (!m_pMaps->getMapcycle().mapcycleGet().empty())
            {
                m_pMaps->getMapcycle().mapcycleNext();
                pge_network::PgePacket newPktMapChange;
                if (!proofps_dd::MsgMapChangeFromServer::initPkt(newPktMapChange, m_pMaps->getMapcycle().mapcycleGetCurrent()))
                {
                    getConsole().EOLn("GUI::%s(): initPkt() FAILED at line %d!", __func__, __LINE__);
                    assert(false);
                }
                m_pPge->getNetwork().getServer().sendToAll(newPktMapChange);
            }
        }

        static const std::string sNotice =
            std::string("Key '") + GAME_INPUT_KEY_MENU_SERVERADMIN + "' toggles this window.";
        drawText(
            ImGui::GetCursorPosX(),
            ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled,
            sNotice);

        if (bCloseThisPopup)
        {
            ImGui::CloseCurrentPopup();
            showHideInGameServerAdminMenu();  // since it is true now, will flip it to false
            // remember: do not return, let the entire function finish as planned with EndPopup() and prev color reset stuff!
        }

        ImGui::EndPopup();
    } // BeginPopupModal()

    style.Colors[ImGuiCol_PopupBg] = prevPopupBgColor;
} // drawInGameServerAdminMenu()

static ImGuiKey_ char2ImGuiKey(const char& c)
{
    assert(ImGuiKey_NamedKey_BEGIN < ImGuiKey_1);
    assert(ImGuiKey_1 > static_cast<int>('1'));
    if ((c >= '1') && (c <= '9'))
    {
        return static_cast<ImGuiKey_>(ImGuiKey_1 - static_cast<int>('1') + static_cast<int>(c));
    }

    switch (c)
    {
    case '+': return ImGuiKey_KeypadAdd;
    case ',': return ImGuiKey_Comma;
    case '.': return ImGuiKey_Period;
    default: return ImGuiKey_None;
    }
}

/**
* Builds Buy menu entries (buttons) into m_vecBuyMenuEntries.
* Consecutive calls after a successful call will skip the build and return the previously returned positive value.
* To force a rebuild, clear m_vecBuyMenuEntries then call this function again.
* 
* @param itCurrentPlayer Might be invalid if for any reason the current player is not in m_pMapPlayers.
*                        For example, when we have just connected to the server and it not yet sent all player bringup messages to us.
* 
* @return A positive value telling the maximum width in pixels required for button labels in the Buy menu.
*         0.f if no data available to build the Buy menu entries.
*/
float proofps_dd::GUI::buildBuyMenuEntries(
    const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer)
{
    assert(m_pMapPlayers);
    if (itCurrentPlayer == m_pMapPlayers->end())
    {
        return 0.f;
    }

    static float fLabelMaxLength = 0.f;
    if (!m_vecBuyMenuEntries.empty())
    {
        // no need to rebuild
        return fLabelMaxLength;
    }

    fLabelMaxLength = 0.f;

    for (int i = 0; i < 2; i++)
    {
        for (const auto& elem : MapItem::mapChar2MapItemType)
        {
            const auto* const wpn = itCurrentPlayer->second.getWeaponInstanceByMapItemType(elem.second);
            if (((i == 0) && !wpn)
                ||
                ((i != 0) && wpn))
            {
                // force weapons to be the first items in vec
                continue;
            }
            std::string sLabel;
            if (wpn)
            {
                sLabel = std::string(1, elem.first) + " - " + wpn->getName();
                m_vecBuyMenuEntries.push_back(
                    { sLabel, wpn->getFilename(), char2ImGuiKey(elem.first), elem.second });
            }
            else
            {
                sLabel = std::string(1, elem.first) + " - " + MapItem::toString(elem.second);
                m_vecBuyMenuEntries.push_back(
                    { sLabel, "", char2ImGuiKey(elem.first), elem.second });
            }
            assert(m_vecBuyMenuEntries.back().m_eKeyCode != ImGuiKey_None);

            const auto fCurrentWpnNameTextSizeWidth = ImGui::CalcTextSize(sLabel.c_str()).x;
            if (fCurrentWpnNameTextSizeWidth > fLabelMaxLength)
            {
                fLabelMaxLength = fCurrentWpnNameTextSizeWidth;
            }
        }
    }

    return fLabelMaxLength;
} // buildBuyMenuEntries()

bool proofps_dd::GUI::initBuyMenuPkt(pge_network::PgePacket& pkt, const BuyMenuPage& eInGameSubMenu)
{
    if ((eInGameSubMenu == BuyMenuPage::None) || (eInGameSubMenu == BuyMenuPage::COUNT))
    {
        assert(false); // crash in debug
        return false;
    }

    if (!proofps_dd::MsgUserInGameMenuCmd::initPkt(pkt, static_cast<int>(InGameMenuState::Buy)))
    {
        getConsole().EOLn("GUI::%s(): initPkt() failed!", __func__);
        assert(false); // crash in debug
        return false;
    }

    proofps_dd::MsgUserInGameMenuCmd& msgUserInGameMenuCmd = pge_network::PgePacket::getMsgAppDataFromPkt<proofps_dd::MsgUserInGameMenuCmd>(pkt);
    msgUserInGameMenuCmd.m_iInGameSubMenu = static_cast<int>(eInGameSubMenu);

    return true;
}

static float getWpnCostToFire(const Weapon& wpn)
{                          
    const auto it = wpn.getVars().find("bullets_default");
    if (it == wpn.getVars().end())
    {
        return 0.f;
    }

    const auto nAmmoPackRoundsCount = it->second.getAsInt();
    return (nAmmoPackRoundsCount > 0) ?
        wpn.getAmmoPrice() / static_cast<float>(nAmmoPackRoundsCount) :
        0;
}

static float getWpnValueCostRatio(const Weapon& wpn, const float fWpnCostToFire)
{
    const float fWpnCostToFirePerSecond = wpn.getFiringRate() * fWpnCostToFire;
    if (fWpnCostToFirePerSecond <= 0.000001f)
    {
        return wpn.getDamagePerSecondRating();
    }

    return wpn.getDamagePerSecondRating() / fWpnCostToFirePerSecond;
}

void proofps_dd::GUI::drawWeaponDetails(
    float fBeginX,
    float fBeginY,
    const Weapon& wpn,
    const proofps_dd::MapItemType& mit,
    const proofps_dd::Player& player)
{
    drawText(fBeginX, fBeginY, wpn.getName());
    
    assert(m_pImFontHudSmallerScaled);
    ImGui::PushFont(m_pImFontHudSmallerScaled);

    drawText(
        fBeginX, ImGui::GetCursorPosY(),
        wpn.getCurrentFiringModeAsString());

    static std::stringstream ssTemp;

    const float fImageX = fBeginX + ImGui::CalcTextSize("(?) StriX: ##.##").x + 20 * m_fScalingFactor;
    const float fImageY = ImGui::GetCursorPosY();

    addHintToItem(
        fBeginX, ImGui::GetCursorPosY() + m_fFontSizePxHudSmallerScaled,
        "Strike Index: Damage done per second.\n"
        "StriX makes comparing weapons easy.\n"
        "Higher is better = bigger slaughter.");
    ssTemp.str("");
    ssTemp << "StriX: " << PFL::makePrintFloatShort(wpn.getDamagePerSecondRating(), 2);
    drawText(ImGui::GetCursorPosX(), ImGui::GetCursorPosY(), ssTemp.str());

    const float fContinueY_1 = ImGui::GetCursorPosY();
    ImGui::SameLine();
    
    const float fWpnConstToFile = getWpnCostToFire(wpn);

    addHintToItem(
        fBeginX, fContinueY_1,
        "Efficiency Index: Value/Cost ratio.\n"
        "While StriX is about pure damage only, EffiX cares about your wallet too.\n"
        "Higher is better = pay less for more damage.");
    ssTemp.str("");
    ssTemp << "EffiX: " << PFL::makePrintFloatShort(getWpnValueCostRatio(wpn, fWpnConstToFile), 2);
    drawText(ImGui::GetCursorPosX(), fContinueY_1, ssTemp.str());

    const float fContinueY_2 = ImGui::GetCursorPosY() + m_fFontSizePxHudSmallerScaled;
    const auto* const wpnImageTex = wpn.getObject3D().getMaterial().getTexture();
    if (wpnImageTex)
    {
        ImGui::SetCursorPos(ImVec2(fImageX, fImageY));
        ImGui::Image(
            (ImTextureID)(intptr_t)wpnImageTex->getInternalNum(),
            ImVec2(128.f * m_fScalingFactor, 64.f * m_fScalingFactor) /* size */,
            { 0, 1 } /* uv0 */, {1, 0} /* uv1 */);
    }

    if (wpn.isAvailable())
    {
        if (player.canTakeItemType(mit))
        {
            drawText(fBeginX, fContinueY_2, "You'll pay for ammo only.");
        }
        else
        {
            drawText(fBeginX, fContinueY_2, "You have full ammo.");
        }
    }
    else
    {
        drawText(fBeginX, fContinueY_2, "You don't have this weapon.");
    }

    ImGui::PushStyleColor(
        ImGuiCol_Text,
        (player.getFiatMoney() >= wpn.getPrice()) ?
        ImVec4(0.0f, 1.0f, 0.0f, 1.0f) :
        ImVec4(1.0f, 0.0f, 0.0f, 1.0f)
    );
    drawText(
        fBeginX, ImGui::GetCursorPosY(),
        "Price: $ " + std::to_string(wpn.getPrice()));
    ImGui::PopStyleColor();

    ImGui::PushStyleColor(
        ImGuiCol_Text,
        (player.getFiatMoney() >= wpn.getAmmoPrice()) ?
        ImVec4(0.0f, 1.0f, 0.0f, 1.0f) :
        ImVec4(1.0f, 0.0f, 0.0f, 1.0f)
    );
    drawText(
        fBeginX, ImGui::GetCursorPosY(),
        "Ammo Price: $ " + std::to_string(wpn.getAmmoPrice()));
    ImGui::PopStyleColor();

    ssTemp.str("");
    ssTemp << "Cost to Fire: $ " << PFL::makePrintFloatShort(fWpnConstToFile, 2);
    drawText(fBeginX, ImGui::GetCursorPosY(), ssTemp.str());

    //drawText(fBeginX, ImGui::GetCursorPosY() + m_fFontSizePxHudSmallerScaled, "Rate of Fire: ");
    //ImGui::SameLine();
    //const auto fSameX_1 = ImGui::GetCursorPosX();
    //ssTemp.str("");
    //ssTemp << PFL::makePrintFloatShort(wpn.getFiringRate(), 1) << " rounds/s";
    //drawText(fSameX_1, ImGui::GetCursorPosY(), ssTemp.str());
    //
    //ssTemp.str("");
    //ssTemp << std::fixed << std::setprecision(1) << wpn.getFiringRate() * 60 << " rounds/min";
    //drawText(fSameX_1, ImGui::GetCursorPosY(), ssTemp.str());
    
    drawText(fBeginX, ImGui::GetCursorPosY() + m_fFontSizePxHudSmallerScaled, "Bullet Rate: ");
    ImGui::SameLine();
    const auto fSameX_2 = ImGui::GetCursorPosX();
    ssTemp.str("");
    ssTemp << PFL::makePrintFloatShort(wpn.getBulletRate(), 1) << " bullets/s";
    drawText(fSameX_2, ImGui::GetCursorPosY(), ssTemp.str());
    
    ssTemp.str("");
    ssTemp << std::fixed << std::setprecision(0) << wpn.getBulletRate() * 60 << " bullets/min";
    drawText(fSameX_2, ImGui::GetCursorPosY(), ssTemp.str());

    ssTemp.str("");
    ssTemp << "Best Aim Accuracy: " << std::fixed << std::setprecision(2)
        << wpn.getAccuracyByPose(false /* moving */, false /* run */, true /* duck */) << "°";
    drawText(fBeginX, ImGui::GetCursorPosY() + m_fFontSizePxHudSmallerScaled, ssTemp.str());

    ImGui::PopFont();
} // drawWeaponDetails()

void proofps_dd::GUI::drawNonWeaponItemDetails(
    float fBeginX,
    float fBeginY,
    const proofps_dd::MapItemType& mit,
    const proofps_dd::Player& player)
{
    drawText(fBeginX, fBeginY, MapItem::toString(mit));

    assert(m_pImFontHudSmallerScaled);
    ImGui::PushFont(m_pImFontHudSmallerScaled);

    const float fImageX = fBeginX + ImGui::CalcTextSize("You can buy more.").x + 20 * m_fScalingFactor;
    const float fImageY = ImGui::GetCursorPosY() + m_fFontSizePxHudSmallerScaled;
    const float fContinueY_2 = fImageY;

    assert(m_pMaps);
    const auto* const mapItemObject = m_pMaps->getReferenceObjectByMapItemType(mit);
    const auto* const itemImageTex = mapItemObject ? mapItemObject->getMaterial().getTexture() : nullptr;
    if (itemImageTex)
    {
        ImGui::SetCursorPos(ImVec2(fImageX, fImageY));
        ImGui::Image(
            (ImTextureID)(intptr_t)itemImageTex->getInternalNum(),
            ImVec2(64.f * m_fScalingFactor, 64.f * m_fScalingFactor) /* size */,
            { 0, 1 } /* uv0 */, { 1, 0 } /* uv1 */);
    }

    if (player.canTakeItemType(mit))
    {
        drawText(fBeginX, fContinueY_2, "You can buy more.");
    }
    else
    {
        drawText(fBeginX, fContinueY_2, "You have enough.");
    }

    assert(m_pConfig);
    assert(m_pPlayerHandling);
    const int nPrice = m_pPlayerHandling->getNonWeaponMapItemPrice(mit, *m_pConfig);
    ImGui::PushStyleColor(
        ImGuiCol_Text,
        (player.getFiatMoney() >= nPrice) ?
        ImVec4(0.0f, 1.0f, 0.0f, 1.0f) :
        ImVec4(1.0f, 0.0f, 0.0f, 1.0f)
    );
    drawText(
        fBeginX, ImGui::GetCursorPosY(),
        "Price: $ " + std::to_string(nPrice));
    ImGui::PopStyleColor();

    ImGui::PopFont();
} // drawNonWeaponItemDetails()

static int getSelectedBuyMenuItemType(
    const std::vector<proofps_dd::GUI::BuyMenuEntry>& vecBuyMenuEntries,
    const WeaponManager& playersWpnMgr,
    const Weapon** wpnShowDetail,
    proofps_dd::MapItemType& mapItemTypeShowDetail,
    const float& fBtnWidth,
    const float& fBtnHeight)
{
    if (!wpnShowDetail)
    {
        assert(false);
        return -1;
    }

    int eBuyingItemType = -1;
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.f, 0.5f));
    for (const auto& menuEntry : vecBuyMenuEntries)
    {
        const Weapon* wpn = nullptr;
        if (menuEntry.m_sKeyToWpnMgr.empty())
        {
            // non-weapon item
            wpn = nullptr;
        }
        else
        {
            // weapon item
            wpn = playersWpnMgr.getWeaponByFilename(menuEntry.m_sKeyToWpnMgr);
            if (!wpn)
            {
                assert(false); // crash in debug
                continue;
            }
        }

        // In case of buttons, remove size argument (ImVec2) to auto-resize.
        if (ImGui::Button(menuEntry.m_sLabel.c_str(), ImVec2(fBtnWidth, fBtnHeight)) || ImGui::IsKeyPressed(menuEntry.m_eKeyCode, false /* repeat */))
        {
            eBuyingItemType = static_cast<int>(menuEntry.m_itemType);
        }

        if (ImGui::IsItemHovered())
        {
            *wpnShowDetail = wpn; // might be null for non-wpn item
            mapItemTypeShowDetail = menuEntry.m_itemType;
        }
    }
    ImGui::PopStyleVar();

    return eBuyingItemType;
} // getSelectedBuyMenuItemType()

/**
* @return True if Buy menu shall be closed, false otherwise.
*/
bool proofps_dd::GUI::processBuyMenuBuyPageSelectedItemType(
    const int& eBuyingItemType, const proofps_dd::Player& player)
{
    if (eBuyingItemType < 0)
    {
        // silent ignore
        return false;
    }

    if (MapItem::getCharByMapItemType(static_cast<MapItemType>(eBuyingItemType)) == '\0')
    {
        getConsole().EOLn("GUI::%s(): getCharByMapItemType() FAILED for item: %d!", __func__, eBuyingItemType);
        assert(false);
        return false;
    }

    const MapItemType eSelectedMapItemType = static_cast<MapItemType>(eBuyingItemType);
    const auto* const pWpnToBuy = player.getWeaponInstanceByMapItemType(eSelectedMapItemType);
    assert(m_pConfig);
    assert(m_pPlayerHandling);
    const int nPrice = m_pPlayerHandling->getItemPriceForPlayer(player, pWpnToBuy, eSelectedMapItemType, *m_pConfig);
    assert(m_pPge);
    assert(m_pSounds);
    if ((player.getFiatMoney() < nPrice) || (nPrice < 0))
    {
        m_pPge->getAudio().playSound(m_pSounds->m_sndBuyMenuItemUnavailable);
        getConsole().EOLn("GUI::%s(): insufficient funds for item: %d, or invalid price: %d!", __func__, eBuyingItemType, nPrice);
        return false;
    }

    if (!player.canTakeItemType(eSelectedMapItemType))
    {
        getConsole().EOLn(
            "GUI::%s(): mapItemType: %d, cannot take!", __func__, eSelectedMapItemType);
        m_pPge->getAudio().playSound(m_pSounds->m_sndBuyMenuItemUnavailable);
        return false;
    }

    pge_network::PgePacket pktUserInGameMenuCmd;
    if (!initBuyMenuPkt(pktUserInGameMenuCmd, BuyMenuPage::Buy))
    {
        getConsole().EOLn("GUI::%s(): initPkt() FAILED at line %d!", __func__, __LINE__);
        assert(false);
        return false;
    }

    proofps_dd::MsgUserInGameMenuCmd::setBuyMenuSelectedItem(pktUserInGameMenuCmd, eBuyingItemType);
    // Instead of using sendToServer() of getClient() or inject() of getServer() instances, we use the send() of
    // their common interface which always points to the initialized instance, which is either client or server.
    m_pPge->getNetwork().getServerClientInstance()->send(pktUserInGameMenuCmd);

    return true;
} // processBuyMenuBuyPageSelectedItemType()

/**
* @param itCurrentPlayer Might be invalid if for any reason the current player is not in m_pMapPlayers.
*                        For example, when we have just connected to the server and it not yet sent all player bringup messages to us.
*/
void proofps_dd::GUI::drawInGameBuyMenuBuyPage(
    const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer)
{
    assert(m_buyMenuPageCurrent == proofps_dd::GUI::BuyMenuPage::Buy);
    assert(m_pPge);

    m_pPge->getPure().getWindow().SetCursorVisible(true);

    constexpr char* const szWindowTitleTemplate = "Buy | Current Balance: $ ########";

    constexpr float fWindowWidthDesired = 500.f;
    // would be good to have this value saved in the class, but for now I'm just copy-pasting it from GUI::initialize():
    const float fWindowWidthMinPixels = ImGui::CalcTextSize(szWindowTitleTemplate).x + 2 * ImGui::GetStyle().WindowPadding.x;

    const float fWpnNameMaxLength = buildBuyMenuEntries(itCurrentPlayer);
    const bool bHaveWeaponData = ((fWpnNameMaxLength > 0.f) && !m_vecBuyMenuEntries.empty());

    const float fButtonWidthMinPixels = fWpnNameMaxLength + 2 * ImGui::GetStyle().FramePadding.x;
    const float fButtonHeightMinPixels = m_fFontSizePxHudGeneralScaled + 2 * ImGui::GetStyle().FramePadding.y;
    const float fBtnWidth = fButtonWidthMinPixels + 30.f;
    const float fBtnHeight = fButtonHeightMinPixels + 10.f;

    const float fWindowWidth = std::max(
        std::max(fWindowWidthDesired * m_fScalingFactor, fWindowWidthMinPixels),
        fWpnNameMaxLength * 2 + 30 /* because the name of the hovered weapon will be placed on the right side too */);

    constexpr int nTextRows = 4; /* 2 x (window title on top + notice text at bottom) */
    const int nButtonRows = m_vecBuyMenuEntries.size();
    const float fContentHeight =
        m_fFontSizePxHudGeneralScaled * nTextRows +
        nButtonRows * fBtnHeight +
        (nTextRows + nButtonRows - 1) * ImGui::GetStyle().ItemSpacing.y;
    const float fWindowHeight = fContentHeight + 2 * ImGui::GetStyle().WindowPadding.y;

    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(fWindowWidth, fWindowHeight), ImGuiCond_Appearing);

    // for now we decide in-game menu transparency based on minimap transparency setting
    const float fPopupBgAlpha =
        m_pPge->getConfigProfiles().getVars()[Minimap::szCvarGuiMinimapTransparent].getAsBool() ? 0.8f : 1.f;
    ImGuiStyle& style = ImGui::GetStyle();
    const auto prevPopupBgColor = style.Colors[ImGuiCol_PopupBg];
    style.Colors[ImGuiCol_PopupBg] = ImVec4(prevPopupBgColor.x, prevPopupBgColor.y, prevPopupBgColor.z, fPopupBgAlpha);

    // we always open the popup here, that is why we are in this function afterall!
    // We would not need this if we were using the regular BeginWindow() stuff, but we want to use this popup/modal window functionality of
    // Dear ImGui so GUI input is restricted to this window, and auto-dim of background is also applied which is nice!
    // Also, OpenPopup() / EndPopup() / CloseCurrentPopup() are explicitly invoked so Dear ImGui can maintain its internal window hierarchy properly.
    constexpr char* const szWindowMenuName = "##WndInGameBuyMenu";
    if (!ImGui::IsPopupOpen(szWindowMenuName))
    {
        ImGui::OpenPopup(szWindowMenuName);
    }

    if (ImGui::BeginPopupModal(szWindowMenuName, NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
    {
        const float fBeginPosX = ImGui::GetCursorPosX();

        if (!bHaveWeaponData)
        {
            drawText(fBeginPosX, ImGui::GetCursorPosY(), "Buy");
            drawText(
                fBeginPosX,
                ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled,
                "Waiting for equipment data ...");

            ImGui::EndPopup();
            style.Colors[ImGuiCol_PopupBg] = prevPopupBgColor;
            return; // returning is allowed because EndPopup() is called and colors got reset.
            // return here so we don't need indendation for the false branch.
        }

        static std::stringstream ssTemp;
        ssTemp.str("");
        ssTemp << "Buy | Current Balance: $ " << PFL::makePrintFloatShort(itCurrentPlayer->second.getFiatMoney(), 2);
        drawText(fBeginPosX, ImGui::GetCursorPosY(), ssTemp.str());
        const float fBeginPosY = ImGui::GetCursorPosY();

        ImGui::SetCursorPos(ImVec2(fBeginPosX, ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled));

        assert(bHaveWeaponData);
        assert(itCurrentPlayer != m_pMapPlayers->end());
        const WeaponManager& wpnMgr = itCurrentPlayer->second.getWeaponManager();

        // If we are here, we can be sure m_vecBuyMenuEntries has at least 1 weapon.
        // By default show details of the 1st weapon in the list, can become null, see later.
        if (!m_wpnShowDetail)
        {
            m_wpnShowDetail = wpnMgr.getWeaponByFilename(m_vecBuyMenuEntries.begin()->m_sKeyToWpnMgr);
        }

        const int eBuyingItemType = getSelectedBuyMenuItemType(
            m_vecBuyMenuEntries,
            wpnMgr,
            &m_wpnShowDetail,
            m_mapItemTypeShowDetail,
            fBtnWidth,
            fBtnHeight);

        const bool bCloseThisPopup = processBuyMenuBuyPageSelectedItemType(eBuyingItemType, itCurrentPlayer->second);

        static const std::string sNotice =
            std::string("Key '") + GAME_INPUT_KEY_MENU_BUY + "' toggles this window.";
        drawText(
            fBeginPosX,
            ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled,
            sNotice);
        
        if (m_wpnShowDetail)
        {
            drawWeaponDetails(
                fBeginPosX + fBtnWidth + 20.f,
                fBeginPosY + fBtnHeight / 2.f,
                *m_wpnShowDetail, m_mapItemTypeShowDetail, itCurrentPlayer->second);
        }
        else
        {
            drawNonWeaponItemDetails(
                fBeginPosX + fBtnWidth + 20.f,
                fBeginPosY + fBtnHeight / 2.f,
                m_mapItemTypeShowDetail, itCurrentPlayer->second);
        }

        if (bCloseThisPopup)
        {
            ImGui::CloseCurrentPopup();
            showHideInGameBuyMenu();  // since it is true now, will flip it to false
            // remember: do not return, let the entire function finish as planned with EndPopup() and prev color reset stuff!
        }

        ImGui::EndPopup();
    } // BeginPopupModal()

    style.Colors[ImGuiCol_PopupBg] = prevPopupBgColor;
} // drawInGameBuyMenuBuyPage()

void proofps_dd::GUI::cleanInGameBuyMenu()
{
    m_vecBuyMenuEntries.clear();
    m_wpnShowDetail = nullptr;

    m_playersListForMoneySendComboBox.clear();
    m_iSelectedItemPlayersListForMoneySendComboBox = -1;
    m_nAmountForMoneySend = 0;

    m_playersListForBountyPutComboBox.clear();
    m_iSelectedItemPlayersListForBountyPutComboBox = -1;
    m_nAmountForPutBounty = 0;
}

void proofps_dd::GUI::updateSendMoneyRecipientCombobox(
    const Player& currentPlayer)
{
    m_playersListForMoneySendComboBox.clear();
    assert(m_pMapPlayers);
    assert(m_pPlayerHandling);
    for (const auto& playerData : *m_pMapPlayers)
    {
        const auto& recipient = playerData.second;
        if (m_pPlayerHandling->canPlayerReceiveMoneyFromPlayer(recipient, currentPlayer))
        {
            m_playersListForMoneySendComboBox += recipient.getName() + '\0';
        }
    }
    m_iSelectedItemPlayersListForMoneySendComboBox =
        m_playersListForMoneySendComboBox.empty() ? -1 : 0;
    m_nAmountForMoneySend = 0;
}

void proofps_dd::GUI::updatePutBountyTargetCombobox(
    const Player& currentPlayer)
{
    m_playersListForBountyPutComboBox.clear();
    assert(m_pMapPlayers);
    assert(m_pPlayerHandling);
    for (const auto& playerData : *m_pMapPlayers)
    {
        const auto& target = playerData.second;
        if (m_pPlayerHandling->canPlayerPutBountyOnPlayer(target, currentPlayer))
        {
            m_playersListForBountyPutComboBox += target.getName() + '\0';
        }
    }
    m_iSelectedItemPlayersListForBountyPutComboBox =
        m_playersListForBountyPutComboBox.empty() ? -1 : 0;
    m_nAmountForPutBounty = 0;
}

void proofps_dd::GUI::drawBuyMenuServicesPageSendMoneyRows(
    const float& fBeginPosX,
    const float& fBtnWidth,
    const float& fBtnHeight,
    const float& fWindowWidth,
    BuyMenuServiceAction& eServiceAction,
    const Player& currentPlayer)
{
    drawText(fBeginPosX, ImGui::GetCursorPosY(), "Send Money (fee: $0)");

    assert(m_pImFontHudSmallerScaled);
    ImGui::PushFont(m_pImFontHudSmallerScaled);

    const float fInputTextBoxAmountWidth = ImGui::CalcTextSize("0000000").x + 50.f;
    ImGui::PushItemWidth(fInputTextBoxAmountWidth);
    if (ImGui::InputInt("$##inputAmountForMoneySend", &m_nAmountForMoneySend, 100, 1000))
    {
        m_nAmountForMoneySend = std::max(0, std::min(static_cast<int>(floor(currentPlayer.getFiatMoney())), m_nAmountForMoneySend));
    }
    ImGui::PopItemWidth();
    ImGui::SameLine();

    drawText(ImGui::GetCursorPosX(), ImGui::GetCursorPosY(), "to:");
    ImGui::SameLine();

    const float nComboboxWidth =
        fWindowWidth - fBeginPosX - ImGui::CalcTextSize("$").x -
        fInputTextBoxAmountWidth - fBtnWidth -
        2 * ImGui::GetStyle().WindowPadding.x - 6 * ImGui::GetStyle().ItemSpacing.x;
    ImGui::PushItemWidth(nComboboxWidth);

    if (ImGui::Combo( /* this is the items_separated_by_zeros version where we don't specify item count */
        "##comboMoneyRecipient",
        &m_iSelectedItemPlayersListForMoneySendComboBox,
        m_playersListForMoneySendComboBox.c_str()))
    {
        // no-op
    }
    ImGui::PopItemWidth();
    ImGui::SameLine();

    // In case of buttons, remove size argument (ImVec2) to auto-resize.
    if (ImGui::Button("Send", ImVec2(fBtnWidth, fBtnHeight)))
    {
        eServiceAction = BuyMenuServiceAction::SendMoney;
    }

    ImGui::PopFont();
} // drawBuyMenuServicesPageSendMoneyRows()

void proofps_dd::GUI::drawBuyMenuServicesPagePutBountyRows(
    const float& fBeginPosX,
    const float& fBtnWidth,
    const float& fBtnHeight,
    const float& fWindowWidth,
    BuyMenuServiceAction& eServiceAction,
    const Player& currentPlayer)
{
    drawText(fBeginPosX, ImGui::GetCursorPosY(), "Put Bounty (fee: 10%)");

    assert(m_pImFontHudSmallerScaled);
    ImGui::PushFont(m_pImFontHudSmallerScaled);

    const float fInputTextBoxAmountWidth = ImGui::CalcTextSize("0000000").x + 50.f;
    ImGui::PushItemWidth(fInputTextBoxAmountWidth);
    if (ImGui::InputInt("$##inputAmountForPutBounty", &m_nAmountForPutBounty, 500, 1000))
    {
        m_nAmountForPutBounty = std::max(0, std::min(static_cast<int>(floor(currentPlayer.getFiatMoney())), m_nAmountForPutBounty));
    }
    ImGui::PopItemWidth();
    ImGui::SameLine();

    drawText(ImGui::GetCursorPosX(), ImGui::GetCursorPosY(), "for:");
    ImGui::SameLine();

    const float nComboboxWidth =
        fWindowWidth - fBeginPosX - ImGui::CalcTextSize("$").x -
        fInputTextBoxAmountWidth - fBtnWidth -
        2 * ImGui::GetStyle().WindowPadding.x - 6 * ImGui::GetStyle().ItemSpacing.x;
    ImGui::PushItemWidth(nComboboxWidth);

    if (ImGui::Combo( /* this is the items_separated_by_zeros version where we don't specify item count */
        "##comboBountyTarget",
        &m_iSelectedItemPlayersListForBountyPutComboBox,
        m_playersListForBountyPutComboBox.c_str()))
    {
        // no-op
    }
    ImGui::PopItemWidth();
    ImGui::SameLine();

    // In case of buttons, remove size argument (ImVec2) to auto-resize.
    if (ImGui::Button("Put", ImVec2(fBtnWidth, fBtnHeight)))
    {
        eServiceAction = BuyMenuServiceAction::PutBounty;
    }

    ImGui::PopFont();
} // drawBuyMenuServicesPagePutBountyRows()

void proofps_dd::GUI::drawBuyMenuServicesPageBuyFragRows(
    const float& fBeginPosX,
    const float& /*fBtnWidth*/,
    const float& fBtnHeight,
    const float& /*fWindowWidth*/,
    BuyMenuServiceAction& eServiceAction,
    const Player& /*currentPlayer*/)
{
    drawText(fBeginPosX, ImGui::GetCursorPosY(), "Buy Frag");

    assert(m_pImFontHudSmallerScaled);
    ImGui::PushFont(m_pImFontHudSmallerScaled);

    assert(m_pConfig);
    const std::string sLabel = "Buy 1 Frag for $ " + std::to_string(m_pConfig->getFragPrice());

    // In case of buttons, remove size argument (ImVec2) to auto-resize.
    if (ImGui::Button(sLabel.c_str(), ImVec2(ImGui::CalcTextSize(sLabel.c_str()).x + 10.f, fBtnHeight)))
    {
        eServiceAction = BuyMenuServiceAction::BuyFrag;
    }

    ImGui::PopFont();
} // drawBuyMenuServicesPageBuyFragRows()

/**
* @return The selected action, which can be None if the user did not select anything.
*/
proofps_dd::GUI::BuyMenuServiceAction proofps_dd::GUI::getBuyMenuServicesPageSelectedAction(
    const float& fBeginPosX,
    const float& fBtnWidth,
    const float& fBtnHeight,
    const float& fWindowWidth,
    const Player& currentPlayer)
{
    BuyMenuServiceAction eServiceAction = BuyMenuServiceAction::None;

    drawBuyMenuServicesPageSendMoneyRows(
        fBeginPosX,
        fBtnWidth,
        fBtnHeight,
        fWindowWidth,
        eServiceAction,
        currentPlayer);

    ImGui::Separator();
    ImGui::NewLine();

    drawBuyMenuServicesPagePutBountyRows(
        fBeginPosX,
        fBtnWidth,
        fBtnHeight,
        fWindowWidth,
        eServiceAction,
        currentPlayer);

    ImGui::Separator();
    ImGui::NewLine();

    drawBuyMenuServicesPageBuyFragRows(
        fBeginPosX,
        fBtnWidth,
        fBtnHeight,
        fWindowWidth,
        eServiceAction,
        currentPlayer);

    return eServiceAction;
} // getBuyMenuServicesPageSelectedAction()

/**
* @param  iSelectedItemPlayersListForMoneySendComboBox Index if player name within the given string.
* @param  playersListForMoneySendComboBox              List of zero-terminated strings of player names.
* @param  connHandle                                   Outgoing: Server-side connection handle of the
*                                                      player whose name is at the specified indexed position
*                                                      in the given string, casted to signed int.
*                                                      Valid only if the function returned true.
* @return True if server-side connection handle has been found, false otherwise.
*/
bool proofps_dd::GUI::getServerSideConnHandleByComboboxItemIndex(
    int iSelectedItemPlayersListComboBox,
    const std::string& playersListComboBox,
    pge_network::PgeNetworkConnectionHandle& connHandle)
{
    if (playersListComboBox.empty())
    {
        // silent ignore
        return false;
    }

    assert(m_pMapPlayers);

    if ((iSelectedItemPlayersListComboBox < 0) ||
        (iSelectedItemPlayersListComboBox >= static_cast<int>(m_pMapPlayers->size())))
    {
        getConsole().EOLn("%s: ERROR: invalid index: %d!", __func__, iSelectedItemPlayersListComboBox);
        return false;
    }

    int iCurrentItemIndex = 0;
    const char* p = playersListComboBox.c_str();
    while (*p && (iCurrentItemIndex != iSelectedItemPlayersListComboBox))
    {
        p += strlen(p) + 1;
        iCurrentItemIndex++;
    }

    const std::string sFoundPlayerName = p;
    if ( sFoundPlayerName.empty() /* *p == '\0' */)
    {
        getConsole().EOLn("%s: ERROR: invalid index: %d!", __func__, iSelectedItemPlayersListComboBox);
        return false;
    }

    for (const auto& connHandlePlayerPair : *m_pMapPlayers)
    {
        if (connHandlePlayerPair.second.getName() == sFoundPlayerName)
        {
            connHandle = static_cast<pge_network::PgeNetworkConnectionHandle>(connHandlePlayerPair.first);
            return true;
        }
    }
    
    getConsole().EOLn("%s: ERROR: not found name for index: %d!", __func__, iSelectedItemPlayersListComboBox);
    return false;
}

bool proofps_dd::GUI::processBuyMenuServicesPageSendMoneyOrPutBounty(
    pge_network::PgePacket& pktUserInGameMenuCmd,
    const BuyMenuServiceAction& eSelectedAction,
    const int& nPrice)
{
    assert(eSelectedAction == BuyMenuServiceAction::SendMoney ||
        (eSelectedAction == BuyMenuServiceAction::PutBounty));

    bool bSuccess = false;
    pge_network::PgeNetworkConnectionHandle iRecipientServerSideConnHandle{};

    switch (eSelectedAction)
    {
    case BuyMenuServiceAction::SendMoney:
        bSuccess =
            getServerSideConnHandleByComboboxItemIndex(
                m_iSelectedItemPlayersListForMoneySendComboBox,
                m_playersListForMoneySendComboBox,
                iRecipientServerSideConnHandle);

        break;
    case BuyMenuServiceAction::PutBounty:
        bSuccess =
            getServerSideConnHandleByComboboxItemIndex(
                m_iSelectedItemPlayersListForBountyPutComboBox,
                m_playersListForBountyPutComboBox,
                iRecipientServerSideConnHandle);
        break;
    }

    if (!bSuccess)
    {
        getConsole().EOLn("GUI::%s(): ERROR: not found target player!", __func__);
        return false;
    }

    // iRecipientServerSideConnHandle is valid here

    proofps_dd::MsgUserInGameMenuCmd::setBuyMenuServiceRecipient(pktUserInGameMenuCmd, static_cast<int>(iRecipientServerSideConnHandle));
    proofps_dd::MsgUserInGameMenuCmd::setBuyMenuServiceAmount(pktUserInGameMenuCmd, nPrice);

    return true;
} // processBuyMenuServicesPageSendMoneyOrPutBounty()

bool proofps_dd::GUI::processBuyMenuServicesPageBuyFrag(
    const BuyMenuServiceAction& eSelectedAction)
{
    assert(eSelectedAction == BuyMenuServiceAction::BuyFrag);
    
    // for now, no additional handling is needed here, server knows frag price anyway

    return true;
} // processBuyMenuServicesPageBuyFrag

/**
* @return True if Buy menu shall be closed, false otherwise.
*/
bool proofps_dd::GUI::processBuyMenuServicesPageSelectedAction(
    const BuyMenuServiceAction& eSelectedAction, proofps_dd::Player& currentPlayer)
{
    if (eSelectedAction == BuyMenuServiceAction::None)
    {
        // silent ignore
        return false;
    }
    assert(eSelectedAction != BuyMenuServiceAction::COUNT);

    assert(m_pConfig);
    int nPrice = 0;
    switch (eSelectedAction)
    {
    case BuyMenuServiceAction::SendMoney:
        nPrice = m_nAmountForMoneySend;
        break;
    case BuyMenuServiceAction::PutBounty:
        nPrice = m_nAmountForPutBounty;
        break;
    case BuyMenuServiceAction::BuyFrag:
        nPrice = m_pConfig->getFragPrice(); // just to let it thru the condition below, but we dont care anyway
        break;
    default:
        getConsole().EOLn("GUI::%s(): ERROR: unhandled action: %d!", __func__, static_cast<int>(eSelectedAction));
        assert(false);
        return false;
    }

    assert(m_pPge);
    assert(m_pSounds);
    if ((currentPlayer.getFiatMoney() < nPrice) || (nPrice <= 0))
    {
        m_pPge->getAudio().playSound(m_pSounds->m_sndBuyMenuItemUnavailable);
        getConsole().EOLn(
            "GUI::%s(): insufficient funds for action: %d, or invalid price: %d!",
            __func__, static_cast<int>(eSelectedAction), nPrice);
        return false;
    }

    pge_network::PgePacket pktUserInGameMenuCmd;
    if (!initBuyMenuPkt(pktUserInGameMenuCmd, BuyMenuPage::Services))
    {
        getConsole().EOLn("GUI::%s(): ERROR: initPkt() FAILED at line %d!", __func__, __LINE__);
        assert(false);
        return false;
    }

    proofps_dd::MsgUserInGameMenuCmd::setBuyMenuSelectedItem(pktUserInGameMenuCmd, static_cast<int>(eSelectedAction));

    bool bSuccess = false;
    switch (eSelectedAction)
    {
    case BuyMenuServiceAction::SendMoney:
    case BuyMenuServiceAction::PutBounty:
        bSuccess = processBuyMenuServicesPageSendMoneyOrPutBounty(pktUserInGameMenuCmd, eSelectedAction, nPrice);
        break;
    case BuyMenuServiceAction::BuyFrag:
        bSuccess = processBuyMenuServicesPageBuyFrag(eSelectedAction);
        break;
    default:
        getConsole().EOLn("GUI::%s(): ERROR: unhandled action: %d!", __func__, static_cast<int>(eSelectedAction));
        assert(false);
        return false;
    }

    if (!bSuccess)
    {
        getConsole().EOLn("GUI::%s(): ERROR: service %d unavailable!", __func__, static_cast<int>(eSelectedAction));
        m_pPge->getAudio().playSound(m_pSounds->m_sndBuyMenuItemUnavailable);
        return false;
    }

    // Instead of using sendToServer() of getClient() or inject() of getServer() instances, we use the send() of
    // their common interface which always points to the initialized instance, which is either client or server.
    m_pPge->getNetwork().getServerClientInstance()->send(pktUserInGameMenuCmd);

    return true;
}

void proofps_dd::GUI::drawInGameBuyMenuFinancialServicesPage(
    const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer)
{
    assert(m_buyMenuPageCurrent == proofps_dd::GUI::BuyMenuPage::Services);

    assert(m_pPge);

    m_pPge->getPure().getWindow().SetCursorVisible(true);

    constexpr char* const szWindowTitleTemplate = "Financial Services | Current Balance: $ ########";

    constexpr float fWindowWidthDesired = 500.f;
    // would be good to have this value saved in the class, but for now I'm just copy-pasting it from GUI::initialize():
    const float fWindowWidthMinPixels = ImGui::CalcTextSize(szWindowTitleTemplate).x + 2 * ImGui::GetStyle().WindowPadding.x;

    assert(m_pMapPlayers);
    const bool bHaveData = (itCurrentPlayer != m_pMapPlayers->end());

    assert(m_pImFontHudSmallerScaled);
    ImGui::PushFont(m_pImFontHudSmallerScaled);
    const float fButtonWidthMinPixels = ImGui::CalcTextSize("Send").x + 2 * ImGui::GetStyle().FramePadding.x;
    ImGui::PopFont();
    const float fButtonHeightMinPixels = m_fFontSizePxHudSmallerScaled + 2 * ImGui::GetStyle().FramePadding.y;
    const float fBtnWidth = fButtonWidthMinPixels + 5.f;
    const float fBtnHeight = fButtonHeightMinPixels;

    const float fWindowWidth = std::max(fWindowWidthDesired * m_fScalingFactor, fWindowWidthMinPixels);

    constexpr int nServices = 3;
    constexpr int nTextRows = nServices + 4; /* 2 x (window title on top + notice text at bottom) */
    constexpr int nButtonRows = nServices;
    constexpr int nSeparators = nServices - 1;
    const float fContentHeight =
        m_fFontSizePxHudGeneralScaled * nTextRows +
        nButtonRows * fBtnHeight +
        (nTextRows + nButtonRows - 1) * ImGui::GetStyle().ItemSpacing.y + 
        nSeparators * (ImGui::GetStyle().ItemSpacing.y + m_fFontSizePxHudGeneralScaled);
    const float fWindowHeight = fContentHeight + 2 * ImGui::GetStyle().WindowPadding.y;

    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(fWindowWidth, fWindowHeight), ImGuiCond_Appearing);

    // for now we decide in-game menu transparency based on minimap transparency setting
    const float fPopupBgAlpha =
        m_pPge->getConfigProfiles().getVars()[Minimap::szCvarGuiMinimapTransparent].getAsBool() ? 0.8f : 1.f;
    ImGuiStyle& style = ImGui::GetStyle();
    const auto prevPopupBgColor = style.Colors[ImGuiCol_PopupBg];
    style.Colors[ImGuiCol_PopupBg] = ImVec4(prevPopupBgColor.x, prevPopupBgColor.y, prevPopupBgColor.z, fPopupBgAlpha);

    // we always open the popup here, that is why we are in this function afterall!
    // We would not need this if we were using the regular BeginWindow() stuff, but we want to use this popup/modal window functionality of
    // Dear ImGui so GUI input is restricted to this window, and auto-dim of background is also applied which is nice!
    // Also, OpenPopup() / EndPopup() / CloseCurrentPopup() are explicitly invoked so Dear ImGui can maintain its internal window hierarchy properly.
    constexpr char* const szWindowMenuName = "##WndInGameFinSvcsMenu";
    if (!ImGui::IsPopupOpen(szWindowMenuName))
    {
        ImGui::OpenPopup(szWindowMenuName);
        if (itCurrentPlayer != m_pMapPlayers->end())
        {
            updateSendMoneyRecipientCombobox(itCurrentPlayer->second);
            updatePutBountyTargetCombobox(itCurrentPlayer->second);
        }
    }

    if (ImGui::BeginPopupModal(szWindowMenuName, NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
    {
        const float fBeginPosX = ImGui::GetCursorPosX();

        if (!bHaveData)
        {
            drawText(fBeginPosX, ImGui::GetCursorPosY(), "Financial Services");
            drawText(
                fBeginPosX,
                ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled,
                "Waiting for data ...");

            ImGui::EndPopup();
            style.Colors[ImGuiCol_PopupBg] = prevPopupBgColor;
            return; // returning is allowed because EndPopup() is called and colors got reset.
            // return here so we don't need indendation for the false branch.
        }

        assert(bHaveData);
        assert(itCurrentPlayer != m_pMapPlayers->end());

        Player& currentPlayer = itCurrentPlayer->second;

        static std::stringstream ssTemp;
        ssTemp.str("");
        ssTemp << "Financial Services | Current Balance: $ " << PFL::makePrintFloatShort(currentPlayer.getFiatMoney(), 2);
        drawText(fBeginPosX, ImGui::GetCursorPosY(), ssTemp.str());

        ImGui::SetCursorPos(ImVec2(fBeginPosX, ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled));
        
        const BuyMenuServiceAction eSelectedAction = getBuyMenuServicesPageSelectedAction(
            fBeginPosX,
            fBtnWidth,
            fBtnHeight,
            fWindowWidth,
            currentPlayer);

        const bool bCloseThisPopup = processBuyMenuServicesPageSelectedAction(eSelectedAction, currentPlayer);

        static const std::string sNotice =
            std::string("Key '") + GAME_INPUT_KEY_MENU_BUY + "' toggles this window.";
        drawText(
            fBeginPosX,
            ImGui::GetCursorPosY() + m_fFontSizePxHudGeneralScaled,
            sNotice);

        if (bCloseThisPopup)
        {
            ImGui::CloseCurrentPopup();
            showHideInGameBuyMenu();  // since it is true now, will flip it to false
            // remember: do not return, let the entire function finish as planned with EndPopup() and prev color reset stuff!
        }

        ImGui::EndPopup();
    } // BeginPopupModal()

    style.Colors[ImGuiCol_PopupBg] = prevPopupBgColor;
} // drawInGameBuyMenuFinancialServicesPage()

void proofps_dd::GUI::drawBuyMenuPages(
    const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer)
{
    switch (m_buyMenuPageCurrent)
    {
    case proofps_dd::GUI::BuyMenuPage::Buy:
        drawInGameBuyMenuBuyPage(itCurrentPlayer);
        break;
    case proofps_dd::GUI::BuyMenuPage::Services:
        drawInGameBuyMenuFinancialServicesPage(itCurrentPlayer);
        break;
    case proofps_dd::GUI::BuyMenuPage::None:
        // fall-through
    case proofps_dd::GUI::BuyMenuPage::COUNT:
        // fall-through
    default:
        break;
    }
} // drawBuyMenuPages()

/**
* @param itCurrentPlayer Might be invalid if for any reason the current player is not in m_pMapPlayers.
*                        For example, when we have just connected to the server and it not yet sent all player bringup messages to us.
*/
void proofps_dd::GUI::drawInGameMenu(
    const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer)
{
    // since drawDearImGuiCb() calls us when (m_currentMenuInMainMenu == MainMenuState::None), and a viewport-sized invisible window is already created

    switch (m_currentMenuInInGameMenu)
    {
    case InGameMenuState::Welcome_TeamSelect_Spectator:
        ImGui::PushFont(m_pImFontHudGeneralScaled);
        drawInGameWelcomeTeamSelectSpectatorMenu(itCurrentPlayer);
        ImGui::PopFont();
        break;
    case InGameMenuState::ServerAdmin:
        ImGui::PushFont(m_pImFontHudGeneralScaled);
        drawInGameServerAdminMenu();
        ImGui::PopFont();
        break;
    case InGameMenuState::Buy:
        ImGui::PushFont(m_pImFontHudGeneralScaled);
        drawBuyMenuPages(itCurrentPlayer);
        ImGui::PopFont();
        break;
    default:
        /* case InGameMenuState::None */
        m_pPge->getPure().getWindow().SetCursorVisible(false);
        break;
    }
}

/**
 * Primary GUI draw function called back by PURE.
 * 
 * PURE invokes this function every frame, AFTER rendering the 2D sticked-to-screen objects (PureObject3D::SetStickedToScreen()).
 * Thus, calculations in this function having effect on the PURE sticked-to-screen objects, will be visible only in the next frame.
 * So in general it is highly recommended to do ONLY Dear ImGui-specific stuff here.
 * 
 * If we want to update something every frame BEFORE rendering the same frame happens, I recommend doing that
 * around PRooFPSddPGE::onGameRunning(). For example, in mainLoopConnectedShared() which is common code for server and clients.
 */
void proofps_dd::GUI::drawDearImGuiCb()
{
    if (m_currentMenuInMainMenu == MainMenuState::None)
    {
        // we are in-game

        const ImGuiViewport* const main_viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(0,0), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(main_viewport->WorkSize.x, main_viewport->WorkSize.y), ImGuiCond_FirstUseEver);

        // this window should cover the full window client area, otherwise getDearImGui2DposXFromPure2DposX() and other functions might not function properly!
        ImGui::Begin("WndInGame", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse);
        {
            // initialize() created these fonts before configuring this as PURE GUI callback function
            assert(m_pImFontFragTableNonScaled);
            assert(m_pImFontHudGeneralScaled);
            ImGui::PushFont(m_pImFontHudGeneralScaled);

            drawCountdownTimerForRespawnOrForcedSpectating();
            updateXHair();
            updateDeathKillEvents();
            updateItemPickupEvents();
            updateServerEvents();

            assert(m_pMinimap);  // initialize() created it before configuring this to be the callback for PURE
            m_pMinimap->draw();

            assert(m_pMapPlayers);
            const auto it = m_pMapPlayers->find(m_pNetworking->getMyServerSideConnectionHandle());
            if (it != m_pMapPlayers->end())
            {
                drawCurrentPlayerInfo(it->second);
                handleSpectatorMode(it->second);
                drawGameModeBasicStuff(it->second);
            }

            ImGui::PopFont();

            drawGameInfoPages();
            drawInGameMenu(it);
        }
        ImGui::End();

        return;
    }
    else if (m_currentMenuInMainMenu == MainMenuState::Exiting)
    {
        return;
    }

    // at this point, we are in the menu

    drawWindowForMainMenu();
} // drawDearImGuiCb()

void proofps_dd::GUI::drawCountdownTimerForRespawnOrForcedSpectating()
{
    if (!m_bShowCountdownTimerForRespawnOrForcedSpectating)
    {
        return;
    }

    const auto gm = GameMode::getGameMode();
    assert(gm);

    const char* const szWaitText =
        gm->isRespawnAllowedAfterDie() ? "... Waiting to Respawn ..." : "... Begin Spectating ...";
    static constexpr char* szWaitText2 = "CLICK to speed it up!";
    
    // if we make pos variables static, they will be wrong upon changing screen resolution!

    assert(m_pPge);
    drawTextHighlighted(
        getDearImGui2DposXforWindowCenteredText(szWaitText),
        (m_pPge->getPure().getCamera().getViewport().size.height / 2.f) - m_fFontSizePxHudGeneralScaled * 2,
        szWaitText);

    drawTextHighlighted(
        getDearImGui2DposXforWindowCenteredText(szWaitText2),
        (m_pPge->getPure().getCamera().getViewport().size.height / 2.f) - m_fFontSizePxHudGeneralScaled,
        szWaitText2);

    assert(m_pConfig);
    if (gm->isRespawnAllowedAfterDie() && (m_pConfig->getPlayerRespawnDelaySeconds() == 0))
    {
        return;
    }

    // client doesn't control respawn, countdown is just an estimation, the recorded die time is when client received
    // the death notification from server, so it is just ROUGHLY exact, but good enough! Server controls the respawn.
    // Client knows the server's configured respawn delay, so we have everything for showing a ROUGH countdown.
    const auto timeDiffMillisecs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - m_timePlayerDied).count();
    
    const float fCountdownProgress =
        gm->isRespawnAllowedAfterDie() ?
        std::min(1.f, timeDiffMillisecs / (static_cast<float>(m_pConfig->getPlayerRespawnDelaySeconds() * 1000))) :
        std::min(1.f, timeDiffMillisecs / (static_cast<float>(5 * 1000)));

    if (!gm->isRespawnAllowedAfterDie() && (fCountdownProgress == 1.f))
    {
        // client automatically hides countdown when progress is done, only
        // after hiding this, the spectator GUI text will be visible and spectator inputs will be accepted.
        m_bShowCountdownTimerForRespawnOrForcedSpectating = false;
        return;
    }

    constexpr float fProgressBarSizeY = 10.f;
    const float fProgressBarSizeX = ImGui::CalcTextSize(szWaitText).x;
    ImGui::SetCursorPos(ImVec2(ImGui::GetWindowSize().x / 2.f - (fProgressBarSizeX / 2.f), ImGui::GetCursorPosY()));

    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.7f, 0.0f, 0.0f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(1.0f, 0.0f, 0.0f, 1.0f));

    ImGui::ProgressBar(fCountdownProgress, ImVec2(fProgressBarSizeX, fProgressBarSizeY), "");

    ImGui::PopStyleColor();
    ImGui::PopStyleColor();

    if (!m_sExtraText_CountdownTimerForRespawnOrForcedSpectating.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, m_colorExtraText_CountdownTimerForRespawnOrForcedSpectating);
        drawTextHighlighted(
            getDearImGui2DposXforWindowCenteredText(m_sExtraText_CountdownTimerForRespawnOrForcedSpectating),
            ImGui::GetCursorPosY(),
            m_sExtraText_CountdownTimerForRespawnOrForcedSpectating);
        ImGui::PopStyleColor();
    }
    if (!m_sExtraText_2_CountdownTimerForRespawnOrForcedSpectating.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, m_colorExtraText_CountdownTimerForRespawnOrForcedSpectating);
        drawTextHighlighted(
            getDearImGui2DposXforWindowCenteredText(m_sExtraText_2_CountdownTimerForRespawnOrForcedSpectating),
            ImGui::GetCursorPosY(),
            m_sExtraText_2_CountdownTimerForRespawnOrForcedSpectating);
        ImGui::PopStyleColor();
    }
}

void proofps_dd::GUI::drawXHairHoverText()
{
    assert(m_pXHair); // only updateXHair() calls this

    if (!m_pXHair->visible() || m_pXHair->getIdText().empty())
    {
        return;
    }

    ImGui::PushStyleColor(ImGuiCol_Text, m_pXHair->getIdTextColor());

    drawTextShadowed(
        getDearImGui2DposXforCenteredText(
            m_pXHair->getIdText(), getDearImGui2DposXFromPure2DposX(m_pXHair->getObject3D().getPosVec().getX())),
        getDearImGui2DposYFromPure2DposY(m_pXHair->getObject3D().getPosVec().getY()) + m_pXHair->getObject3D().getSizeVec().getY() / 2.f,
        m_pXHair->getIdText());

    ImGui::PopStyleColor();
}

void proofps_dd::GUI::drawXHairAboveText()
{
    assert(m_pXHair); // only updateXHair() calls this

    if (!m_pXHair->visible() || m_pXHair->getAboveText().empty())
    {
        return;
    }

    ImGui::PushStyleColor(ImGuiCol_Text, m_pXHair->getAboveTextColor());

    drawTextHighlighted(
        getDearImGui2DposXforCenteredText(
            m_pXHair->getAboveText(), getDearImGui2DposXFromPure2DposX(m_pXHair->getObject3D().getPosVec().getX())),
        getDearImGui2DposYFromPure2DposY(m_pXHair->getObject3D().getPosVec().getY()) - m_pXHair->getObject3D().getSizeVec().getY() - 5,
        m_pXHair->getAboveText());

    ImGui::PopStyleColor();
}

void proofps_dd::GUI::updateXHair()
{
    assert(m_pXHair);  // initialize() created it before configuring drawDearImGuiCb() to be the callback for PURE

    // RFR: in the future this , but first drawTextShadowed need to be moved to separate class
    // so that both GUI and XHair classes can utilize it
    drawXHairHoverText();
    drawXHairAboveText();
}

void proofps_dd::GUI::drawCurrentPlayerInfo(const proofps_dd::Player& player)
{
    assert(m_pPge);
    assert(m_pMinimap);  // initialize() created it before configuring drawDearImGuiCb() to be the callback for PURE

    // I think we should show health and armor only when xhair is also visible, however xhair is not always properly controlled but hidden by loading screen,
    // so I would rather stick to minimap visibility now which is controlled more better
    if (!m_pMinimap->visible())
    {
        return;
    }

    // we start at the bottom of the screen, in reverse order from bottom to top
    const float fStartY = m_pPge->getPure().getCamera().getViewport().size.height - m_fFontSizePxHudGeneralScaled - 10 /* spacing from viewport bottom edge */;
    ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPosX(), fStartY));
    if (m_pPge->getConfigProfiles().getVars()["testing"].getAsBool())
    {
        if (m_pNetworking->isServer())
        {
            drawTextHighlighted(10, fStartY, "Server, Testing Mode");
        }
        else
        {
            drawTextHighlighted(10, fStartY, "Client, IP: " + player.getIpAddress() + ", Testing Mode");
        }
    }
    else
    {
        // empty text draw, just to calculate 'fYdiffBetweenRows' properly
        drawTextHighlighted(10, fStartY, "");
    }

    const Player* pPlayer = &player;
    const bool bWeAreSpectatingNow = player.isInSpectatorMode() || player.isForcedSpectating();
    if (bWeAreSpectatingNow)
    {
        if (m_pCamera->cameraGetSpectatingView() == CameraHandling::SpectatingView::Free)
        {
            return;
        }
        
        // Players are added/deleted before each frame, and GUI as drawn at the end of each frame, so
        // in theory cameraGetPlayerConnectionHandleToFollowWhenSpectating() always returns a valid
        // conn handle if we are in SpectatingView::PlayerFollow view now, however to be safe we are
        // still checking its validity.
        assert(m_pMapPlayers);
        const auto itSpectatedPlayer = m_pMapPlayers->find(m_pCamera->cameraGetPlayerConnectionHandleToFollowWhenSpectating());
        if (itSpectatedPlayer == m_pMapPlayers->end())
        {
            return;
        }

        // From this point player ref will be the spectated player, not us!
        pPlayer = &(itSpectatedPlayer->second);
    }

    assert(pPlayer);

    const float fYdiffBetweenRows = ImGui::GetCursorPos().y - fStartY; // now we know the vertical distance between each row as Dear ImGui calculated

    const Weapon* wpnCurrent = pPlayer->getWeaponManager().getCurrentWeapon();
    if (wpnCurrent)
    {
        const auto itCVarWpnName = wpnCurrent->getVars().find("name");

        if (itCVarWpnName != wpnCurrent->getVars().end())
        {
            if (wpnCurrent->getType() == Weapon::Type::Melee)
            {
                drawTextHighlighted(
                    10,
                    ImGui::GetCursorPos().y - 3 * fYdiffBetweenRows,
                    itCVarWpnName->second.getAsString());
            }
            else
            {
                if (bWeAreSpectatingNow)
                {
                    // other players' weapon mag and unmag is not synchronized across clients, therefore we can print current weapon name only
                    drawTextHighlighted(
                        10,
                        ImGui::GetCursorPos().y - 3 * fYdiffBetweenRows,
                        itCVarWpnName->second.getAsString());
                }
                else
                {
                    drawTextHighlighted(
                        10,
                        ImGui::GetCursorPos().y - 3 * fYdiffBetweenRows,
                        itCVarWpnName->second.getAsString() + ": " +
                        std::to_string(wpnCurrent->getMagBulletCount()) + " / " +
                        std::to_string(wpnCurrent->getUnmagBulletCount()));
                }
            }
            
            if (!bWeAreSpectatingNow)
            {
                // obviously we don't know if these events are for this weapon because player might had already changed the weapon since ammo pickup,
                // so in case of weapon change, we definitely need to clear these ammo change events
                updatePlayerAmmoChangeEvents();
            }
        }
    }
    
    drawTextHighlighted(10, ImGui::GetCursorPos().y - 3 * fYdiffBetweenRows, "Armor: " + std::to_string(pPlayer->getArmor()) + " %");
    if (!bWeAreSpectatingNow)  /* we are not aware of change events for other players, only ours */
    {
        updatePlayerApChangeEvents();
    }

    drawTextHighlighted(10, ImGui::GetCursorPos().y - 2 * fYdiffBetweenRows, "Health: " + std::to_string(pPlayer->getHealth()) + " %");
    if (!bWeAreSpectatingNow)  /* we are not aware of change events for other players, only ours */
    {
        updatePlayerHpChangeEvents();
    }

    if (!bWeAreSpectatingNow)  /* we are not aware of other players' money, only ours */
    {
        if (m_pConfig->isFinanceEnabled())
        {
            //const float fRightPosXlimit = m_pPge->getPure().getCamera().getViewport().size.width - 10;
            const int nFiatMoneyAsInteger = static_cast<int>(floor(pPlayer->getFiatMoney()));
            static int nFiatMoneyAsIntegerPrevious = 0;
            static std::string sFiatMoneyAsInteger = "$ #########";
            if (nFiatMoneyAsInteger != nFiatMoneyAsIntegerPrevious)
            {
                nFiatMoneyAsIntegerPrevious = nFiatMoneyAsInteger;
                sFiatMoneyAsInteger = "$ " + std::to_string(nFiatMoneyAsInteger);
            }
            drawTextHighlighted(
                //getDearImGui2DposXforRightAdjustedText(sFiatMoneyAsInteger, fRightPosXlimit),
                10,
                //fStartY,
                ImGui::GetCursorPos().y - 2 * fYdiffBetweenRows,
                sFiatMoneyAsInteger);
            updatePlayerFiatMoneyChangeEvents();
        }
    }

    if (pPlayer->hasJetLax())
    {
        if (pPlayer->hasAntiGravityActive())
        {
            ImGui::PushStyleColor(
                ImGuiCol_Text,
                ImVec4(1.0f, 0.0f, 0.0f, 1.0f)
            );
        }
        drawTextHighlighted(
            10,
            ImGui::GetCursorPos().y - 3 * fYdiffBetweenRows,
            "Inventory: JetLax: " + std::to_string(static_cast<int>(std::lroundf(pPlayer->getCurrentInventoryItemPower()))) + " %");
        if (pPlayer->hasAntiGravityActive())
        {
            ImGui::PopStyleColor();
        }

        if (!bWeAreSpectatingNow) /* we are not aware of change events for other players, only ours */
        {
            updatePlayerInventoryChangeEvents();
        }
    }

    if (pPlayer->getBounty() > 0)
    {
        ImGui::PushStyleColor(
            ImGuiCol_Text,
            ImVec4(1.0f, 0.0f, 0.0f, 1.0f)
        );

        const int nBounty = pPlayer->getBounty();
        static int nBountyPrevious = 0;
        static std::string sBounty = "Bounty Warning: $ ######### !";
        if (nBounty != nBountyPrevious)
        {
            nBountyPrevious = nBounty;
            sBounty = "Bounty Warning: $ " + std::to_string(nBounty) + " !";
        }
        drawTextHighlighted(
            10,
            ImGui::GetCursorPos().y - 2 * fYdiffBetweenRows,
            sBounty);

        ImGui::PopStyleColor();
    }
}

/**
* @return Seconds remaining until the earliest relevant game timer expires.
*         In round-based games, this is the number of seconds in until the currend round ends, or
*         the number of seconds until the game ends (if there is game time limit set), whichever would happen earlier.
*         In other game modes, this is the number of seconds until the game ends (if there is game time limit set).
*         -1 is returned when such expiration does not exist, in such case nothing shall be displayed on the HUD.
*/
int proofps_dd::GUI::getEarliestTimeExpirationSeconds()
{
    const auto gm = GameMode::getGameMode();
    assert(gm);

    if (gm->isRoundBased())
    {
        const TeamRoundGameMode* const pTRGmode = dynamic_cast<const proofps_dd::TeamRoundGameMode*>(gm);
        if (pTRGmode)
        {
            if (pTRGmode->getFSM().getState() != TeamRoundGameMode::RoundStateFSM::RoundState::Play)
            {
                // display countdown only in Play state because other states display state countdown above XHair
                return -1;
            }

            if (pTRGmode->getFSM().getRoundTimeLimitSecs() == 0)
            {
                if (gm->getTimeLimitSecs() == 0)
                {
                    // neither round time limit nor game time limit
                    return -1;
                }
                // have game time limit only
                return static_cast<int>(gm->getTimeRemainingMillisecs() / 1000);
            }
            if (gm->getTimeLimitSecs() == 0)
            {
                // have round time limit only, no game time limit
                return static_cast<int>(pTRGmode->getFSM().getTimeRemainingInCurrentStateSeconds());
            }
            // we have both round time- and game time limit too
            return std::min(
                static_cast<int>(gm->getTimeRemainingMillisecs() / 1000),
                static_cast<int>(pTRGmode->getFSM().getTimeRemainingInCurrentStateSeconds()));
        }
        else
        {
            getConsole().EOLn("PRooFPSddPGE::%s(): ERROR: pTRGmode null!", __func__);
            return -1;
        }
    }

    // assuming DM or TDM
    
    if (gm->getTimeLimitSecs() == 0)
    {
        // no game time limit
        return -1;
    }

    // have game time limit
    return static_cast<int>(gm->getTimeRemainingMillisecs() / 1000);
}

void proofps_dd::GUI::drawGameModeBasicStuff(const proofps_dd::Player& currentPlayer)
{
    assert(m_pMinimap);  // initialize() created it before configuring drawDearImGuiCb() to be the callback for PURE

    // Minimap visibility is properly controlled, so use it here too
    if (!m_pMinimap->visible())
    {
        return;
    }

    const int nSecondsRemaining = getEarliestTimeExpirationSeconds();
    if (nSecondsRemaining < 0)
    {
        return;
    }

    const int nMinutes = nSecondsRemaining / 60;
    const int nSeconds = nSecondsRemaining % 60;

    std::string sDisplayedCountdown;
    if (nMinutes < 10)
    {
        sDisplayedCountdown = "0";
    }
    sDisplayedCountdown += std::to_string(nMinutes) + ":";
    
    if (nSeconds < 10)
    {
        sDisplayedCountdown += "0";
    }
    sDisplayedCountdown += std::to_string(nSeconds);

    assert(m_pPge);

    const bool bRedText = ((nMinutes == 0) && (nSeconds < 10) && ((nSeconds % 2) == 0));
    const bool bYellowText = ((nMinutes == 0) && (nSeconds < 10) && ((nSeconds % 2) == 1));
    if (bRedText)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.0f, 0.0f, 1.0f));
    }
    else if (bYellowText)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 0.0f, 1.0f));
    }

    const float fPosY = m_pPge->getPure().getCamera().getViewport().size.height - m_fFontSizePxHudGeneralScaled - 10 /* spacing from viewport bottom edge */;
    drawTextHighlighted(
        getDearImGui2DposXforCenteredText(sDisplayedCountdown, getDearImGui2DposXFromPure2DposX(0)),
        fPosY,
        sDisplayedCountdown);

    if (bRedText || bYellowText)
    {
        ImGui::PopStyleColor();
    }

    static int nPrevSeconds{};
    // playing sound only for not recently booted up players is actually a trick:
    // if we change map, then right after loading the new map, for a very short period of time the remaining time is not updated,
    // therefore it could be either 0 or other value triggering playing sound. So I don't play such sound if player just has recently
    // booted up. The remaining time will be very quickly updated in the meantime.
    const bool bCurrentPlayerRecentlyBootedUp =
        (std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - currentPlayer.getTimeBootedUp()).count() < 2);
    const bool bPlaySound = (nPrevSeconds != nSeconds) && (bRedText || bYellowText) && !bCurrentPlayerRecentlyBootedUp;
    if (bPlaySound)
    {
        nPrevSeconds = nSeconds;
        assert(m_pSounds);
        if (nSeconds > 0)
        {
            m_pPge->getAudio().playSound(m_pSounds->m_sndCountdown_1s_short);
        }
        else
        {
            m_pPge->getAudio().playSound(m_pSounds->m_sndCountdown_1s_long);
        }
    }
}

void proofps_dd::GUI::updateDeathKillEvents()
{
    // similar to updateXHair(), we are doing like this because text drawing is implemented in GUI, it should be somewhere else, then EventLister could be more independent

    assert(m_pEventsDeathKill);  // initialize() created it before configuring drawDearImGuiCb() to be the callback for PURE
    
    m_pEventsDeathKill->update();

    // TODO: move this draw logic to DrawableEventLister::draw(), after drawTextHighlighted() is moved to separate compilation unit!
    const float fRightPosXlimit = m_pPge->getPure().getCamera().getViewport().size.width - 10;
    ImGui::SetCursorPosY(50 + m_fFontSizePxHudGeneralScaled); /* FPS is somewhere above with legacy text rendering still, we dont exactly know where */
    
    // TODO: 'eventsQ' cannot be const due to one-time update of elem.m_event.m_fTextWidthPixels below ...
    auto& eventsQ = m_pEventsDeathKill->getEvents();
    size_t i = eventsQ.rbegin_index();
    for (size_t n = 0; n < eventsQ.size(); n++)
    {
        // TODO: 'elem' cannot be const due to one-time update of m_fTextWidthPixels below ...
        auto& elem = eventsQ.underlying_array()[i];
        if (elem.m_event.m_sKiller.empty())
        {
            // TODO: one-time m_fTextWidthPixels update should be in ctor of DeathKillEvent but when it is invoked the current font is different!
            if (elem.m_event.m_fTextWidthPixels == 0.f)
            {
                elem.m_event.m_fTextWidthPixels = ImGui::CalcTextSize((elem.m_event.m_sKilled + elem.m_event.m_sAuxText).c_str()).x;
            }

            ImGui::PushStyleColor(
                ImGuiCol_Text,
                elem.m_event.m_clrKilled
            );
            
            drawTextHighlighted(
                fRightPosXlimit - elem.m_event.m_fTextWidthPixels,
                ImGui::GetCursorPos().y,
                elem.m_event.m_sKilled);

            ImGui::SameLine(0.f, 0.f);
            drawTextHighlighted(
                ImGui::GetCursorPos().x,
                ImGui::GetCursorPos().y,
                elem.m_event.m_sAuxText);
            
            ImGui::PopStyleColor();
        }
        else
        {
            // TODO: one-time m_fTextWidthPixels update should be in ctor of DeathKillEvent but when it is invoked the current font is different!
            if (elem.m_event.m_fTextWidthPixels == 0.f)
            {
                elem.m_event.m_fTextWidthPixels = ImGui::CalcTextSize((elem.m_event.m_sKiller + elem.m_event.m_sAuxText + elem.m_event.m_sKilled).c_str()).x;
            }

            ImGui::PushStyleColor(
                ImGuiCol_Text,
                elem.m_event.m_clrKiller
            );
            
            drawTextHighlighted(
                fRightPosXlimit - elem.m_event.m_fTextWidthPixels,
                ImGui::GetCursorPos().y,
                elem.m_event.m_sKiller);

            ImGui::SameLine(0.f, 0.f);
            drawTextHighlighted(
                ImGui::GetCursorPos().x,
                ImGui::GetCursorPos().y,
                elem.m_event.m_sAuxText);

            ImGui::PopStyleColor();
            ImGui::PushStyleColor(
                ImGuiCol_Text,
                elem.m_event.m_clrKilled
            );

            ImGui::SameLine(0.f, 0.f);
            drawTextHighlighted(
                ImGui::GetCursorPos().x,
                ImGui::GetCursorPos().y,
                elem.m_event.m_sKilled);
            
            ImGui::PopStyleColor();
        }

        i = eventsQ.prev_index(i);
    }
}

void proofps_dd::GUI::updateItemPickupEvents()
{
    assert(m_pEventsItemPickup);  // initialize() created it before configuring drawDearImGuiCb() to be the callback for PURE

    m_pEventsItemPickup->update();

    // TODO: move this draw logic to DrawableEventLister::draw(), after drawTextHighlighted() is moved to separate compilation unit!
    const float fRightPosXlimit = m_pPge->getPure().getCamera().getViewport().size.width - 10;
    ImGui::SetCursorPosY( /* should be below m_pEventsDeathKill events */ m_pEventsDeathKill->getEventCountLimit() * (m_fFontSizePxHudGeneralScaled + 3) + 20);

    auto& eventsQ = m_pEventsItemPickup->getEvents();
    size_t i = eventsQ.rbegin_index();
    for (size_t n = 0; n < eventsQ.size(); n++)
    {
        const auto& elem = eventsQ.underlying_array()[i];
        drawTextHighlighted(
            getDearImGui2DposXforRightAdjustedText(elem.m_event.m_str, fRightPosXlimit),
            ImGui::GetCursorPos().y,
            elem.m_event.m_str);
        
        i = eventsQ.prev_index(i);
    }
}

void proofps_dd::GUI::updatePlayerInventoryChangeEvents()
{
    assert(m_pEventsPlayerInventoryChange);  // initialize() created it before configuring drawDearImGuiCb() to be the callback for PURE

    m_pEventsPlayerInventoryChange->update();

    // TODO: move this draw logic to new class NumericChangeEventLister::draw(), after DrawableEventLister class is already implemented!

    auto& eventsQ = m_pEventsPlayerInventoryChange->getEvents();
    size_t i = eventsQ.rbegin_index();
    for (size_t n = 0; n < eventsQ.size(); n++)
    {
        ImGui::SameLine();

        const auto& elem = eventsQ.underlying_array()[i];

        ImGui::PushStyleColor(
            ImGuiCol_Text,
            ImVec4(0.0f, 1.0f, 0.0f, 1.0f)
        );

        drawTextHighlighted(
            ImGui::GetCursorPos().x,
            ImGui::GetCursorPos().y,
            elem.m_event.m_str);

        ImGui::PopStyleColor();

        i = eventsQ.prev_index(i);
    }
}

void proofps_dd::GUI::updatePlayerHpChangeEvents()
{
    assert(m_pEventsPlayerHpChange);  // initialize() created it before configuring drawDearImGuiCb() to be the callback for PURE

    m_pEventsPlayerHpChange->update();

    // TODO: move this draw logic to new class NumericChangeEventLister::draw(), after DrawableEventLister class is already implemented!

    auto& eventsQ = m_pEventsPlayerHpChange->getEvents();
    size_t i = eventsQ.rbegin_index();
    for (size_t n = 0; n < eventsQ.size(); n++)
    {
        ImGui::SameLine();

        const auto& elem = eventsQ.underlying_array()[i];

        // We use stol() only for determining color of text, so in case of exception we just use default color, not a critical error.
        // In the future, NumericChangeEventLister won't need this because addItem() will accept numbers.
        int nHpChange = 0;
        try
        {
            nHpChange = static_cast<int>(std::stol(elem.m_event.m_str));
        }
        catch (const std::exception&) {}

        /* value of 0 will be red, but anyway we don't expect 0 to be in this container since it is about CHANGES */
        ImGui::PushStyleColor(
            ImGuiCol_Text,
            (nHpChange > 0) ?
            ImVec4(0.0f, 1.0f, 0.0f, 1.0f) :
            ImVec4(1.0f, 0.0f, 0.0f, 1.0f)
        );

        drawTextHighlighted(
            ImGui::GetCursorPos().x,
            ImGui::GetCursorPos().y,
            (nHpChange >= 0) ? ("+" + elem.m_event.m_str + "%") : (elem.m_event.m_str + "%"));

        ImGui::PopStyleColor();

        i = eventsQ.prev_index(i);
    }
}

void proofps_dd::GUI::updatePlayerApChangeEvents()
{
    // TODO: very bad: this is basically redundant copy of updatePlayerHpChangeEvents()

    assert(m_pEventsPlayerApChange);  // initialize() created it before configuring drawDearImGuiCb() to be the callback for PURE

    m_pEventsPlayerApChange->update();

    // TODO: move this draw logic to new class NumericChangeEventLister::draw(), after DrawableEventLister class is already implemented!

    auto& eventsQ = m_pEventsPlayerApChange->getEvents();
    size_t i = eventsQ.rbegin_index();
    for (size_t n = 0; n < eventsQ.size(); n++)
    {
        ImGui::SameLine();

        const auto& elem = eventsQ.underlying_array()[i];

        // We use stol() only for determining color of text, so in case of exception we just use default color, not a critical error.
        // In the future, NumericChangeEventLister won't need this because addItem() will accept numbers.
        int nApChange = 0;
        try
        {
            nApChange = static_cast<int>(std::stol(elem.m_event.m_str));
        }
        catch (const std::exception&) {}

        /* value of 0 will be red, but anyway we don't expect 0 to be in this container since it is about CHANGES */
        ImGui::PushStyleColor(
            ImGuiCol_Text,
            (nApChange > 0) ?
            ImVec4(0.0f, 1.0f, 0.0f, 1.0f) :
            ImVec4(1.0f, 0.0f, 0.0f, 1.0f)
        );

        drawTextHighlighted(
            ImGui::GetCursorPos().x,
            ImGui::GetCursorPos().y,
            (nApChange >= 0) ? ("+" + elem.m_event.m_str + "%") : (elem.m_event.m_str + "%"));

        ImGui::PopStyleColor();

        i = eventsQ.prev_index(i);
    }
}

void proofps_dd::GUI::updatePlayerFiatMoneyChangeEvents()
{
    // TODO: very bad: this is basically redundant copy of updatePlayerHpChangeEvents()

    assert(m_pEventsPlayerFiatMoneyChange);  // initialize() created it before configuring drawDearImGuiCb() to be the callback for PURE

    m_pEventsPlayerFiatMoneyChange->update();

    // TODO: move this draw logic to new class NumericChangeEventLister::draw(), after DrawableEventLister class is already implemented!

    auto& eventsQ = m_pEventsPlayerFiatMoneyChange->getEvents();
    size_t i = eventsQ.rbegin_index();
    for (size_t n = 0; n < eventsQ.size(); n++)
    {
        ImGui::SameLine();

        const auto& elem = eventsQ.underlying_array()[i];

        // We use stol() only for determining color of text, so in case of exception we just use default color, not a critical error.
        // In the future, NumericChangeEventLister won't need this because addItem() will accept numbers.
        int nValueChange = 0;
        try
        {
            nValueChange = static_cast<int>(std::stol(elem.m_event.m_str));
        }
        catch (const std::exception&) {}

        /* value of 0 will be red, but anyway we don't expect 0 to be in this container since it is about CHANGES */
        // note that we put only positive changes into this event list, but anyway I leave the code handle non-positive as well
        ImGui::PushStyleColor(
            ImGuiCol_Text,
            (nValueChange > 0) ?
            ImVec4(0.0f, 1.0f, 0.0f, 1.0f) :
            ImVec4(1.0f, 0.0f, 0.0f, 1.0f)
        );

        drawTextHighlighted(
            ImGui::GetCursorPos().x,
            ImGui::GetCursorPos().y,
            "$ " + ((nValueChange >= 0) ? ("+" + elem.m_event.m_str) : elem.m_event.m_str));

        ImGui::PopStyleColor();

        i = eventsQ.prev_index(i);
    }
}

void proofps_dd::GUI::updatePlayerAmmoChangeEvents()
{
    // TODO: very bad: this is basically redundant copy of updatePlayerHpChangeEvents()

    assert(m_pEventsPlayerAmmoChange);  // initialize() created it before configuring drawDearImGuiCb() to be the callback for PURE

    m_pEventsPlayerAmmoChange->update();

    // TODO: move this draw logic to new class NumericChangeEventLister::draw(), after DrawableEventLister class is already implemented!

    auto& eventsQ = m_pEventsPlayerAmmoChange->getEvents();
    size_t i = eventsQ.rbegin_index();
    for (size_t n = 0; n < eventsQ.size(); n++)
    {
        ImGui::SameLine();

        const auto& elem = eventsQ.underlying_array()[i];

        // We use stol() only for determining color of text, so in case of exception we just use default color, not a critical error.
        // In the future, NumericChangeEventLister won't need this because addItem() will accept numbers.
        int nAmmoChange = 0;
        try
        {
            nAmmoChange = static_cast<int>(std::stol(elem.m_event.m_str));
        }
        catch (const std::exception&) {}

        /* value of 0 will be red, but anyway we don't expect 0 to be in this container since it is about CHANGES */
        // note that we put only positive changes into this event list, but anyway I leave the code handle non-positive as well
        ImGui::PushStyleColor(
            ImGuiCol_Text,
            (nAmmoChange > 0) ?
            ImVec4(0.0f, 1.0f, 0.0f, 1.0f) :
            ImVec4(1.0f, 0.0f, 0.0f, 1.0f)
        );

        drawTextHighlighted(
            ImGui::GetCursorPos().x,
            ImGui::GetCursorPos().y,
            (nAmmoChange >= 0) ? ("+" + elem.m_event.m_str) : (elem.m_event.m_str));

        ImGui::PopStyleColor();

        i = eventsQ.prev_index(i);
    }
}

void proofps_dd::GUI::updateServerEvents()
{
    assert(m_pEventsServer);  // initialize() created it before configuring drawDearImGuiCb() to be the callback for PURE

    m_pEventsServer->update();

    // TODO: move this draw logic to ServerEventLister::draw(), after drawTextHighlighted() is moved to separate compilation unit!
    
    assert(m_pMinimap);
    ImGui::SetCursorPosY(m_pMinimap->getMinimapSizeInPixels().y /* minimap size is limited anyway relative to screen so we are good this way */ + 20.f);

    auto& eventsQ = m_pEventsServer->getEvents();
    size_t i = eventsQ.rbegin_index();
    for (size_t n = 0; n < eventsQ.size(); n++)
    {
        const auto& elem = eventsQ.underlying_array()[i];

        switch (elem.m_event.m_eEventType)
        {
        case ServerEvent::EventType::Connected:
            [[fallthrough]];
        case ServerEvent::EventType::Disconnected:
            ImGui::PushStyleColor(
                ImGuiCol_Text,
                elem.m_event.m_clrPlayerName
            );
            drawTextHighlighted(
                ImGui::GetCursorPos().x,
                ImGui::GetCursorPos().y,
                elem.m_event.m_sPlayerName + elem.m_event.m_sAuxText);
            ImGui::PopStyleColor();
            break;

        case ServerEvent::EventType::TeamChanged:
            ImGui::PushStyleColor(
                ImGuiCol_Text,
                elem.m_event.m_clrPlayerName
            );
            drawTextHighlighted(
                ImGui::GetCursorPos().x,
                ImGui::GetCursorPos().y,
                elem.m_event.m_sPlayerName);
            ImGui::SameLine(0.f, 0.f);

            ImGui::PopStyleColor();
            ImGui::PushStyleColor(
                ImGuiCol_Text,
                elem.m_event.m_clrSecondary
            );
            drawTextHighlighted(
                ImGui::GetCursorPos().x,
                ImGui::GetCursorPos().y,
                elem.m_event.m_sAuxText);
            ImGui::PopStyleColor();
            break;

        default: // ExplosionMultiKill, GameRestarted, NewRound, etc.
            drawTextHighlighted(
                ImGui::GetCursorPos().x,
                ImGui::GetCursorPos().y,
                elem.m_event.m_sAuxText);
        }

        i = eventsQ.prev_index(i);
    }
}

void proofps_dd::GUI::calculatePlayerNameColWidthAndTableWidthPixels(
    float& fTableWidthPixels,
    float& fPlayerNameColWidthPixels,
    float fPlayerNameColReqWidthPixels /* can be greater than 0 for an initial required width in pixels */,
    const float& fTableColIndentPixels,
    const float& fColsTotalWidthAfterPlayerNameCol)
{
    assert(GameMode::getGameMode());

    // calculating the max required width for player names, I do this to limit the space for column 0 if I can, to make sure table is not too wide.
    // Unlike with other columns having their width determined by their header text, here we allow Player Name column to be flexible, by calculating
    // a good enough width based on player names, but obviously we maximize it so table will fit into 90% width of viewport width.
    for (const auto& player : GameMode::getGameMode()->getPlayersTable())
    {
        const float fPlayerNameReqWidthPixels = ImGui::CalcTextSize(player.m_sName.c_str()).x + 2 * ImGui::GetStyle().ItemSpacing.x + fTableColIndentPixels;
        if (fPlayerNameReqWidthPixels > fPlayerNameColReqWidthPixels)
        {
            fPlayerNameColReqWidthPixels = fPlayerNameReqWidthPixels;
        }
    }

    const float fTableMaxWidthPixels = ImGui::GetWindowSize().x * 0.9f;
    const float fAvailWidthForPlayerNameColPixels = fTableMaxWidthPixels - fColsTotalWidthAfterPlayerNameCol;
    if (fAvailWidthForPlayerNameColPixels > fPlayerNameColReqWidthPixels)
    {
        fPlayerNameColWidthPixels = fPlayerNameColReqWidthPixels + 20.f /* somehow I need this extra few pixels added */;
        fTableWidthPixels = fPlayerNameColWidthPixels + fColsTotalWidthAfterPlayerNameCol;
    }
    else
    {
        fPlayerNameColWidthPixels = fAvailWidthForPlayerNameColPixels;
        fTableWidthPixels = ImGui::GetWindowSize().x * 0.9f;
    }
} // calculatePlayerNameColWidthAndTableWidthPixels()

/**
* Can be used in general to calculate several properties of a table for showing player data.
* After calling this function, the table can be drawn using the calculated outgoing parameters.
* 
* The width of the first column will be dynamically selected based on the length of all player names in GameMode::getPlayersTable().
* This is because we always put player names in the first column of such table.
* Still it can happen that we need to truncate a player name, so we always keep enough horizontal space for the other columns.
* The width of the other columns is determined by the required width of the column labels, not by the player data in those columns.
*
* @param vecHeaderLabels           Column header labels.
*                                  Size of this vector tells the number of columns in the table.
* @param fTableColIndentPixels     The indentation within cells, in pixels.
*                                  Requires the ImGuiTableColumnFlags_IndentEnable table flag.
* @param vecColumnWidthsPixels     Out argument: for all columns, the calculated width in pixels will be placed here by the function.
*                                  Shall be empty when passing in to the function.
* @param fTableStartPosX           Out argument: horizontal position of the left edge of the table will be placed here by the function,
*                                  in Dear ImGui coordinate system.
* @param fTableWidthPixels         Out argument: as the name says, the width of the table in pixels will be placed here by the function.
* @param fPlayerNameColWidthPixels Out argument: the final calculated width of the first column, in pixels, will be placed here by the function.
* @param fTableHeightPixels        Out argument: as the name says, the height of the table in pixels will be placed here by the function.
*                                  For now it is fixed 80% of window height.
*/
void proofps_dd::GUI::calculatePlayersTableGeometry(
    const std::vector<const char*>& vecHeaderLabels,
    const float& fTableColIndentPixels,
    std::vector<float>& vecColumnWidthsPixels,
    float& fTableStartPosX,
    float& fTableWidthPixels,
    float& fPlayerNameColWidthPixels,
    float& fTableHeightPixels)
{
    assert(!vecHeaderLabels.empty());
    assert(vecColumnWidthsPixels.empty());

    vecColumnWidthsPixels.reserve(vecHeaderLabels.size());
    vecColumnWidthsPixels.push_back(0.f);  /* col 0 width will be calculated later as fPlayerNameColWidthPixels */
    for (size_t i = 1; i < vecHeaderLabels.size(); i++)
    {
        vecColumnWidthsPixels.push_back(
            ImGui::CalcTextSize(vecHeaderLabels[i]).x +
            2 * ImGui::GetStyle().ItemSpacing.x /* style item spacing is used as table column padding */ +
            fTableColIndentPixels);
    }
    assert(vecHeaderLabels.size() == vecColumnWidthsPixels.size());

    const float fColsTotalWidthAfterPlayerNameCol = std::accumulate(vecColumnWidthsPixels.begin(), vecColumnWidthsPixels.end(), 0.f);

    const float fPlayerNameColReqWidthPixels = ImGui::CalcTextSize(vecHeaderLabels[0]).x + 2 * ImGui::GetStyle().ItemSpacing.x + fTableColIndentPixels;

    calculatePlayerNameColWidthAndTableWidthPixels(
        fTableWidthPixels,
        fPlayerNameColWidthPixels,
        fPlayerNameColReqWidthPixels,
        fTableColIndentPixels,
        fColsTotalWidthAfterPlayerNameCol);

    fTableStartPosX = std::roundf((ImGui::GetWindowSize().x - fTableWidthPixels) / 2.f);
    fTableHeightPixels = ImGui::GetWindowSize().y * 0.8f; // fixed height, but since we are not drawing frames, it will look as variable height
} // calculatePlayersTableGeometry()

/**
* Can be used in general to print a caption above a table, before starting to draw the table.
* 
* @param sTableCaption        Text to be used as caption above the table.
* @param fStartPosY           Vertical 2D-position in Dear ImGui coordinate system where the caption will be placed.
* @param fTableStartPosX      Horizontal position of the left edge of the table, in Dear ImGui coordinate system.
* @param fTableWidthPixels    As the name says.
*                             Together with fTableStartPosX they are used to decide if the text will also placed horizontally
*                             to fTableStartPosX, or more to the left in case of too long caption relative to screen size.
*/
void proofps_dd::GUI::drawTableCaption(
    const std::string& sTableCaption,
    const float& fStartPosY,
    const float& fTableStartPosX,
    const float& fTableWidthPixels)
{
    const float fTableCaptionWidthPixels = ImGui::CalcTextSize(sTableCaption.c_str()).x;
    ImGui::SetCursorPos(
        ImVec2(
            (fTableWidthPixels < fTableCaptionWidthPixels) ?
            std::roundf((ImGui::GetWindowSize().x - fTableCaptionWidthPixels) / 2.f) :
            fTableStartPosX,
            fStartPosY));
    drawTextHighlighted(ImGui::GetCursorPosX(), fStartPosY, sTableCaption);
}

/**
* Same as drawTableCaptionColored() but with extra color argument for setting text foreground color.
*/
void proofps_dd::GUI::drawTableCaptionColored(
    const std::string& sTableCaption,
    const float& fStartPosY,
    const float& fTableStartPosX,
    const float& fTableWidthPixels,
    const ImVec4& color)
{
    ImGui::PushStyleColor(ImGuiCol_Text, color);

    drawTableCaption(
        sTableCaption,
        fStartPosY,
        fTableStartPosX,
        fTableWidthPixels);

    ImGui::PopStyleColor();
}

/**
* Draws a row for the given player in the frag table.
* Signature must comply with CbColumnLoopForPlayerFunc.
* 
* Prerequisites:
*  - we are after ImGui::BeginTable() but before ImGui::EndTable(),
*  - columns are already set up using ImGui::TableSetupColumn(),
*  - table header row is already drawn using ImGui::TableHeadersRow(),
*  - this function is called within a loop where ImGui::TableNextRow() precedes this function.
*/
void proofps_dd::GUI::drawFragTable_columnLoopForPlayer(
    const proofps_dd::PlayersTableRow& player,
    const std::vector<const char*>& vecHeaderLabels,
    const int& iColNetworkDataStart)
{
    assert(m_pNetworking);
    assert(m_pPge);
    assert(iColNetworkDataStart < static_cast<int>(vecHeaderLabels.size()));

    // nColumnCount is to limit the column count for the server player, in which case we don't query network data (it would lead to error).
    // We need this limit only for server instance, since client-side frag table does not even show any network data.
    // Prerequisite for this logic to work is that first N columns are identical for both the client- and server-side frag tables.
    const int nColumnCount =
        m_pNetworking->isServer() ?
        ((player.m_connHandle == pge_network::ServerConnHandle) ?
            iColNetworkDataStart :
            static_cast<int>(vecHeaderLabels.size())) :
        static_cast<int>(vecHeaderLabels.size());

    ImGui::PushStyleColor(ImGuiCol_Text, getImVec4fromPureColor(TeamDeathMatchMode::getTeamColor(player.m_iTeamId)));

    for (int iCol = 0; iCol < nColumnCount; iCol++)
    {
        ImGui::TableSetColumnIndex(iCol);
        switch (iCol)
        {
        case 0:
            ImGuiTextTableCurrentCellShortenedFit(
                player.m_sName
                /*"WWWWWWWWW0WWWWWWWWW0WWWWWWWWW0WWWWWWWWW0WWWW"*/
                /*"megszentsegtelenithetetlensegeskedeseitekert"*/,
                3);
            break;
        case 1:
        {
            assert(m_pMapPlayers);
            const auto itPlayer = m_pMapPlayers->find(player.m_connHandle);
            if (itPlayer != m_pMapPlayers->end())
            {
                if (itPlayer->second.isInSpectatorMode())
                {
                    ImGuiTextTableCurrentCellRightAdjusted("N/A");
                }
                else if (std::as_const(itPlayer->second).getHealth() == 0)
                {
                    ImGuiTextTableCurrentCellRightAdjusted("Dead");
                }
            }
            else
            {
                // should not happen
                ImGuiTextTableCurrentCellRightAdjusted("N/A");
            }
        }
            break;
        case 2:
            ImGuiTextTableCurrentCellRightAdjusted(
                GameMode::getRank(player)
            /*"Cl0wN"*/);
            break;
        case 3:
            ImGuiTextTableCurrentCellRightAdjusted(std::to_string(player.m_nFrags) /*"999"*/);
            break;
        case 4:
            ImGuiTextTableCurrentCellRightAdjusted(std::to_string(player.m_nDeaths) /*"999"*/);
            break;
        case 5:
            ImGuiTextTableCurrentCellRightAdjusted(std::to_string(player.m_nSuicides) /*"999"*/);
            break;
        case 6:
            ImGuiTextTableCurrentCellRightAdjusted(
                (player.m_nShotsFired > 0) ?
                std::to_string(std::lroundf(player.m_fFiringAcc * 100)) + " %" /*"100 %"*/ :
                "-");
            break;
        case 7:
            ImGuiTextTableCurrentCellRightAdjusted(std::to_string(player.m_nShotsFired) /*"9999999"*/);
            break;
        case 8:
            ImGuiTextTableCurrentCellRightAdjusted(
                std::to_string(m_pPge->getNetwork().getServer().getPing(player.m_connHandle, true)) /*"999"*/);
            break;
        default:
            assert(false); // crash in debug
        }
    } // end for iCol
    ImGui::PopStyleColor();
} // drawFragTable_columnLoopForPlayer()

/**
* Can be used in general to draw a players table with the specified geometry and content.
* First column always contains player names, therefore it has dynamic width based on the length of all player names.
* Players are fetched using GameMode::getPlayersTable().
* 
* RFR: a more abstract table drawing function could be made with slight modification:
* pass the rows also to this function (e.g. GameMode::getPlayersTable()) and then it could be used for anything else than players.
* 
* For some of the arguments, you can use calculatePlayersTableGeometry() for determining them before calling this function.
* 
* TODO: str_id in BeginTable() might needs to be unique for each call! Investigate!
*
* @param vecHeaderLabels           Column header labels.
*                                  Size of this vector tells the number of columns in the table.
* @param fTableColIndentPixels     The indentation within cells, in pixels.
* @param vecColumnWidthsPixels     For all columns, the required width in pixels.
* @param fTableStartPosX           Horizontal position of the left edge of the table, in Dear ImGui coordinate system.
* @param fTableWidthPixels         As the name says, the width of the table in pixels.
* @param fPlayerNameColWidthPixels The width of the first column, in pixels.
* @param fTableHeightPixels        As the name says, the height of the table in pixels.
*                                  For now it is not used, height is automatically determined by Dear ImGui!
*                                  I need this behavior so I dont need to calculate height by myself.
*                                  This auto behavior is comfy so I can put multiple tables under each other without manually calculating their heights.
* @param iColNetworkDataStart      Index of first column showing client network data (e.g. ping).
*                                  Used only by server instance, ignored by client instances.
*                                  See real use-case example in drawFragTable().
* 
* @param cbIsPlayerValidForCurrentRowFunc Function that decides if current player belongs to this table/row, or not.
*                                         For example, if you want to display players within a specific team only, you can
*                                         pass such a function that checks player's team ID and returns true or false.
* 
* @param cbColumnLoopForPlayerFunc Function that fills in the row cells with data for the current player.
*                                  It is called back in loop by this function for each player (row).
*                                  This player shall iterate and fill columns within the current row using ImGui::TableSetColumnIndex() or ImGui::TableNextColumn().
*/
void proofps_dd::GUI::drawPlayersTable(
    const std::vector<const char*>& vecHeaderLabels,
    const float& fTableColIndentPixels,
    const std::vector<float>& vecColumnWidthsPixels,
    const float& fTableStartPosX,
    const float& fTableWidthPixels,
    const float& fPlayerNameColWidthPixels,
    const float& /*fTableHeightPixels*/,
    const int& iColNetworkDataStart /* server-side only */,
    CbIsPlayerValidForCurrentRowFunc cbIsPlayerValidForCurrentRowFunc,
    CbColumnLoopForPlayerFunc cbColumnLoopForPlayerFunc)
{
    /*
    * Copied this from imgui.h:
    * // - The DEFAULT sizing policies are:
    * //    - Default to ImGuiTableFlags_SizingFixedFit    if ScrollX is on, or if host window has ImGuiWindowFlags_AlwaysAutoResize.
    * //    - Default to ImGuiTableFlags_SizingStretchSame if ScrollX is off.
    * // - When ScrollX is off:
    * //    - Table defaults to ImGuiTableFlags_SizingStretchSame -> all Columns defaults to ImGuiTableColumnFlags_WidthStretch with same weight.
    * //    - Columns sizing policy allowed: Stretch (default), Fixed/Auto.
    * //    - Fixed Columns (if any) will generally obtain their requested width (unless the table cannot fit them all).
    * //    - Stretch Columns will share the remaining width according to their respective weight.
    * //    - Mixed Fixed/Stretch columns is possible but has various side-effects on resizing behaviors.
    * //      The typical use of mixing sizing policies is: any number of LEADING Fixed columns, followed by one or two TRAILING Stretch columns.
    * //      (this is because the visible order of columns have subtle but necessary effects on how they react to manual resizing).
    *
    * Based on above info, my table defaults to ImGuiTableFlags_SizingStretchSame since I dont use either ScrollX for the table or ImGuiWindowFlags_AlwaysAutoResize window.
    * But I can still change it to ImGuiTableFlags_SizingFixedFit or ImGuiTableFlags_SizingStretchProp if I want to.
    * Thus columns default to ImGuiTableColumnFlags_WidthStretch but I can change it to ImGuiTableColumnFlags_WidthFixed, I can even mix them.
    * However, for me the leading column (player name) should be stretched to content and all remaining columns should be fixed.
    * But I cannot properly stretch by column since I go row-by-row, not by column-to-column.
    * So anyway, since I'm calculating table width and height below in pixels, I'm using the column width calculated above based on header text,
    * and then calculate col0 width by subtracting their total width from table width.
    * Note that I'm using ImGuiTableColumnFlags_WidthStretch for all columns because I want the calculated widths to be treated as weights and not
    * strict widths in pixels, so ImGui will find out the exact pixels. Also, with ImGuiTableColumnFlags_WidthFixed the widths were wrong for some
    * unknown reason, but I think this weighted config will be just fine.
    */
    constexpr ImGuiTableFlags tblFlags =
        ImGuiTableFlags_RowBg | 
        /*ImGuiTableFlags_Borders | From v0.5 I could use it, explained in comment for ImGuiStyleVar_CellPadding. */
        /*ImGuiTableFlags_ScrollY | turned this off in v0.5 so I can pass 0 for vertical size and ImGui does auto-resize vertically */
        ImGuiTableFlags_SizingStretchProp;

    // I wrote majority of this code before v0.5.
    // At that time I could not use ImGuiTableFlags_Borders flag.
    // Not changing cellpadding since it requires ImGuiTableFlags_Borders flags which I could not use before v0.5.
    // Why I could not use the borders flag before v0.5?
    // Because before v0.5 I used fixed height for the table, 80% of screen height.
    // With the borders flag, this lead to borders being drawn in that size, even though table in reality was much less taller due to less players.
    // However, from v0.5, I pass 0.f vertical size for the table, leading to auto-sizing vertically, so I could use the borders flag also, and
    // because of that, the cellpadding too.
    // However, I never tried re-enabling this cellpadding property, I'm still sticking to the Indent() with the ImGuiTableColumnFlags_IndentEnable flag.
    // If something is working, dont touch it.
    //ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(5.f /* horizontal padding in pixels*/, 2.f /* vertical padding in pixels */));

    ImGui::SetCursorPos(ImVec2(fTableStartPosX, ImGui::GetCursorPosY()));

    // not sure about the performance impact of table rendering but Dear ImGui's Table API is so flexible and sophisticated, I decided to use it for
    // stuff like frag table, etc.

    ImGui::BeginDisabled_proof88();

    // TODO: str_id in BeginTable() might needs to be unique for each call! Investigate!
    // Note that ScrollY flag has effect on how the given vertical size is treated, read sizing comments in imgui_tables.cpp!
    if (ImGui::BeginTable("tbl_frag", static_cast<int>(vecHeaderLabels.size()), tblFlags, ImVec2(fTableWidthPixels, 0.f /*fTableHeightPixels*/)))
    {
        //ImGui::TableSetupScrollFreeze(1, 1); // Before v0.5 ScrollY flag was enabled, now I don't use it, so I can pass 0.f vertical height for auto-sizing.
        ImGui::Indent(fTableColIndentPixels); // applies to all cell contents; set only once, unindent at the end; requires ImGuiTableColumnFlags_IndentEnable
        size_t iHdrCol = 0;
        for (const auto& hdr : vecHeaderLabels)
        {
            // Reason why this is commented, is explained already above.
            //if (iHdrCol < 5)
            //{
            //    // 1-line header texts should be roughly vertically centered
            //    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(5.f /* horizontal padding in pixels*/, 10.f /* vertical padding in pixels */));
            //}
            ImGui::TableSetupColumn(
                hdr,
                ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_IndentEnable,
                /* due to ImGuiTableFlags_SizingStretchProp, these are not strict pixels but weights */
                iHdrCol == 0 ? fPlayerNameColWidthPixels : vecColumnWidthsPixels[iHdrCol]);

            //if (iHdrCol < 5)
            //{
            //    ImGui::PopStyleVar();
            //}

            iHdrCol++;
        }

        // ImGui calculates multi-line header text height properly so we dont need to set custom row height.
        // TODO: unfortunately, I cannot use my centering function for header cells the same way as I can for ordinary cells, even when I tried
        // to emit header cells manually using TableHeader(). This is why all text in header cells are not adjusted.
        // Only WA I can think about is if I simply dont use the header feature, instead I'm manually manipulating properties for row 0 in the loop.
        ImGui::TableHeadersRow();
        for (int iReplicateRowsForExperimenting = 0; iReplicateRowsForExperimenting < 1; iReplicateRowsForExperimenting++)
        {
            for (const auto& player : GameMode::getGameMode()->getPlayersTable())
            {
                if (!cbIsPlayerValidForCurrentRowFunc(player))
                {
                    continue;
                }

                ImGui::TableNextRow();
                if (m_pNetworking->isMyConnection(player.m_connHandle))
                {
                    static const auto imClrTableRowHighlightedU32 = ImGui::GetColorU32(imClrTableRowHighlightedVec4);
                    // applies only to the current row, no need to reset
                    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, imClrTableRowHighlightedU32);
                }

                cbColumnLoopForPlayerFunc(player, vecHeaderLabels, iColNetworkDataStart);
            } // end for players
        } // end for iReplicateRowsForExperimenting
        ImGui::Unindent(fTableColIndentPixels);
        ImGui::EndTable();
    } // end BeginTable

    ImGui::EndDisabled_proof88();

    //ImGui::PopStyleVar();
} // drawPlayersTable()

/**
* Draws frag table(s) where player stats such as frags are visible.
* Might draw 1 or more tables depending on game mode type.
* Players are fetched from GameMode::getPlayersTable().
* 
* @param sCaption             This separate text will be rendered above the frag table(s).
* @param fStartPosY           Vertical 2D-position in Dear ImGui coordinate system where sTableCaption will be placed.
*                             The frag table is placed right below sTableCaption.
* @param vecHeaderLabels      Column header labels.
*                             Size of this vector tells the number of columns in the table.
* @param iColNetworkDataStart Index of first column showing client network data (e.g. ping).
*                             Used only by server instance, ignored by client instances.
*                             Compared to client instances, the server instance shows additional column(s) in the frag table.
*                             These extra columns are for showing client network data.
*                             However, we don't show such for the server player itself, so the extra columns stay empty for the server player.                 
*/
void proofps_dd::GUI::drawFragTable(
    const std::string& sCaption,
    const float& fStartPosY,
    const std::vector<const char*>& vecHeaderLabels,
    const int& iColNetworkDataStart /* server-side only */)
{
    assert(m_pNetworking);
    const proofps_dd::GameMode* const pGameMode = GameMode::getGameMode();
    assert(pGameMode);
    assert(m_pPge);

    static constexpr float fTableColIndentPixels = 4.f;

    /* since actually I dont use fTableHeightPixels, it is enough to calculate table geometry only once, as
       these horizontal pos and size stuff will be valid for all tables I'm drawing here */
    std::vector<float> vecColumnWidthsPixels;
    float fTableStartPosX;
    float fTableWidthPixels;
    float fPlayerNameColWidthPixels;
    float fTableHeightPixels;
    calculatePlayersTableGeometry(
        vecHeaderLabels,
        fTableColIndentPixels,
        vecColumnWidthsPixels,
        fTableStartPosX,
        fTableWidthPixels,
        fPlayerNameColWidthPixels,
        fTableHeightPixels
    );

    drawTableCaption(
        sCaption,
        fStartPosY,
        fTableStartPosX,
        fTableWidthPixels
    );

    const int nTablesCount =
        pGameMode->isTeamBasedGame() ?
        3 /* 2 for teams + 1 for spectators */ :
        2 /* 1 for playing + 1 for spectators */;

    // in DM, everybody is in team 0, but in TDM, only players without team are in team 0, however
    // I want those no-team players to be listed in the last table.
    // Therefore, within the loop below, team order shall be 1,2 for TDM and only 0 for DM.
    unsigned int iTeam =
        nTablesCount > 2 ?
        iTeam = 1 :
        iTeam = 0;

    // might become null at this point, so check before using it!
    const proofps_dd::TeamDeathMatchMode* const tdm = dynamic_cast<const proofps_dd::TeamDeathMatchMode*>(pGameMode);
    const proofps_dd::TeamRoundGameMode* const trg = dynamic_cast<const proofps_dd::TeamRoundGameMode*>(pGameMode);

    // first draw tables for non-spectating players
    for (int i = 1; i <= nTablesCount-1; i++)
    {
        // optional team table caption/header
        if (pGameMode->isTeamBasedGame())
        {
            assert(tdm);
            assert(iTeam != 0);

            static std::string sTeamTableCaption; // hopefully fast enough with being static
            
            const unsigned int nPlayersCount = tdm->getTeamPlayersCount(iTeam);
            sTeamTableCaption =
                "Team " + std::to_string(iTeam) + " has " +
                std::to_string(nPlayersCount) + " player";
            
            if ((nPlayersCount == 0) || (nPlayersCount > 1))
            {
                sTeamTableCaption += "s";
            }
            
            if (pGameMode->isRoundBased())
            {
                assert(trg);
                const unsigned int nTeamScoreCount = trg->getTeamRoundWins(iTeam);
                sTeamTableCaption += " and " + std::to_string(nTeamScoreCount) + " round win";
                if ((nTeamScoreCount == 0) || (nTeamScoreCount > 1))
                {
                    sTeamTableCaption += "s";
                }
            }
            else
            {
                const int nTeamFragsCount = tdm->getTeamFrags(iTeam);
                sTeamTableCaption += " with " + std::to_string(nTeamFragsCount) + " total frag";
                if ((nTeamFragsCount == 0) || (abs(nTeamFragsCount) > 1))
                {
                    sTeamTableCaption += "s";
                }
            }

            drawTableCaptionColored(
                sTeamTableCaption,
                ImGui::GetCursorPosY(),
                fTableStartPosX,
                fTableWidthPixels,
                getImVec4fromPureColor(TeamDeathMatchMode::getTeamColor(iTeam))
            );

            // this will bring the table vertically closer to its caption, we dont need the item spacing gap here
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y);
        }

        // draw table content
        drawPlayersTable(
            vecHeaderLabels,
            fTableColIndentPixels,
            vecColumnWidthsPixels,
            fTableStartPosX,
            fTableWidthPixels,
            fPlayerNameColWidthPixels,
            fTableHeightPixels,
            iColNetworkDataStart,
            [iTeam](const proofps_dd::PlayersTableRow& player) {
                return !player.m_bSpectatorMode && (player.m_iTeamId == iTeam); },
            drawFragTable_columnLoopForPlayer
        );

        ++iTeam;
    } // end non-spectating players

    // From v0.7, spectator mode is added, and players having team assigned can be also spectators, they also go into the bottom table.
    // In TDM, players with team id 0 is possible only in spectator mode, therefore we dont need to check for team id == 0 here.
    // We do not want to draw an empty table for unassigned players in ANY game mode.
    const unsigned int nUnassignedPlayersCount = pGameMode->getSpectatorModePlayersCount();
    const bool bDrawUnassignedPlayersTable = (nUnassignedPlayersCount > 0u);

    // then draw table for spectating players (only if there is any)
    if ( bDrawUnassignedPlayersTable )
    {
        static std::string sSpectatorTableCaption; // hopefully fast enough with being static
        sSpectatorTableCaption =
            std::to_string(nUnassignedPlayersCount) +
            std::string(" Spectator");
        if ((nUnassignedPlayersCount == 0) || (nUnassignedPlayersCount > 1))
        {
            sSpectatorTableCaption += "s";
        };

        drawTableCaptionColored(
            sSpectatorTableCaption,
            ImGui::GetCursorPosY(),
            fTableStartPosX,
            fTableWidthPixels,
            getImVec4fromPureColor(TeamDeathMatchMode::getTeamColor(0))
        );

        // this will bring the table vertically closer to its caption, we dont need the item spacing gap here
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y);

        // draw table content
        drawPlayersTable(
            vecHeaderLabels,
            fTableColIndentPixels,
            vecColumnWidthsPixels,
            fTableStartPosX,
            fTableWidthPixels,
            fPlayerNameColWidthPixels,
            fTableHeightPixels,
            iColNetworkDataStart,
            [](const proofps_dd::PlayersTableRow& player) { return player.m_bSpectatorMode; },
            drawFragTable_columnLoopForPlayer
        );
    } // end spectating players

    if (!pGameMode->isGameWon())
    {
        static const std::string sTeamSelectNotice =
            std::string("Use '") + GAME_INPUT_KEY_MENU_TEAMSELECTION + "' key to join or spectate.";
        drawTableCaption(
            sTeamSelectNotice,
            ImGui::GetCursorPosY(),
            fTableStartPosX,
            fTableWidthPixels
        );
    }
} // drawFragTable()

/**
* Server-only logic to be called for GameInfoPage::FragTable is selected by user (by TAB key as of v0.5).
*
* Draws frag table with caption showing optional game goal status (e.g. time left).
* Players are fetched from GameMode::getPlayersTable().
*/
void proofps_dd::GUI::drawGameObjectivesServer(const std::string& sCaption, const float& fStartPosY)
{
    assert(m_pNetworking && m_pNetworking->isServer());
    assert(m_gameInfoPageCurrent == GameInfoPage::FragTable);

    // keep this in sync with drawGameObjectivesClient()
    static const std::vector<const char*> vecHeaderLabels = {
        "Name",
        "Status",
        "Rank  ", /* add spaces so more width will be added to the col */
        "Frags",
        "Deaths",
        "Suicides",
        "Aim\nAccuracy",
        "Shots\nFired",
        "Ping"
    };

    drawFragTable(sCaption, fStartPosY, vecHeaderLabels, 8 /* iColNetworkDataStart */);
}  // drawGameObjectivesServer()

/**
* Client-only logic to be called for GameInfoPage::FragTable is selected by user (by TAB key as of v0.5).
*
* Draws frag table with caption showing optional game goal status (e.g. time left).
* Players are fetched from GameMode::getPlayersTable().
*/
void proofps_dd::GUI::drawGameObjectivesClient(const std::string& sCaption, const float& fStartPosY)
{
    assert(m_pNetworking && !m_pNetworking->isServer());
    assert(m_gameInfoPageCurrent == GameInfoPage::FragTable);

    // keep this in sync with drawGameObjectivesServer()
    static const std::vector<const char*> vecHeaderLabels = {
        "Name",
        "Status",
        "Rank  ", /* add spaces so more width will be added to the col */
        "Frags",
        "Deaths",
        "Suicides",
        "Aim\nAccuracy",
        "Shots\nFired"
    };

    drawFragTable(sCaption, fStartPosY, vecHeaderLabels, -1 /* iColNetworkDataStart ignored on client-side */);
}  // drawGameObjectivesClient()

/**
* Draws a row for the given player in the players network debug data table.
* Signature must comply with CbColumnLoopForPlayerFunc.
*
* Prerequisites:
*  - we are after ImGui::BeginTable() but before ImGui::EndTable(),
*  - columns are already set up using ImGui::TableSetupColumn(),
*  - table header row is already drawn using ImGui::TableHeadersRow(),
*  - this function is called within a loop where ImGui::TableNextRow() precedes this function.
*/
void proofps_dd::GUI::drawAllPlayersDebugDataTableServer_columnLoopForPlayer(
    const proofps_dd::PlayersTableRow& player,
    const std::vector<const char*>& vecHeaderLabels,
    const int& iColNetworkDataStart)
{
    assert(m_pPge);
    assert(iColNetworkDataStart < static_cast<int>(vecHeaderLabels.size()));

    // nColumnCount is to limit the column count for the server, in which case we don't query network dbg data
    const int nColumnCount = (player.m_connHandle == pge_network::ServerConnHandle) ?
        iColNetworkDataStart : static_cast<int>(vecHeaderLabels.size());
    for (int iCol = 0; iCol < nColumnCount; iCol++)
    {
        ImGui::TableSetColumnIndex(iCol);
        switch (iCol)
        {
        case 0:
            ImGuiTextTableCurrentCellShortenedFit(
                player.m_sName
                /*"WWWWWWWWW0WWWWWWWWW0WWWWWWWWW0WWWWWWWWW0WWWW"*/
                /*"megszentsegtelenithetetlensegeskedeseitekert"*/,
                3);
            break;
        case 1:
            ImGuiTextTableCurrentCellRightAdjusted(
                std::to_string(m_pPge->getNetwork().getServer().getPing(player.m_connHandle, true)) /*"999"*/);
            break;
        case 2:
        {
            std::stringstream ssQuality;
            ssQuality << std::fixed << std::setprecision(2) << m_pPge->getNetwork().getServer().getQualityLocal(player.m_connHandle, false) <<
                "/" << m_pPge->getNetwork().getServer().getQualityRemote(player.m_connHandle, false);
            ImGuiTextTableCurrentCellRightAdjusted(ssQuality.str().c_str() /*"0.90/-0.90"*/);
        }
        break;
        case 3:
            ImGuiTextTableCurrentCellRightAdjusted(
                (std::to_string(std::lround(m_pPge->getNetwork().getServer().getTxByteRate(player.m_connHandle, false))) + "/" +
                    std::to_string(std::lround(m_pPge->getNetwork().getServer().getRxByteRate(player.m_connHandle, false)))).c_str()
            /*"999/9999"*/);
            break;
        case 4:
            ImGuiTextTableCurrentCellRightAdjusted(
                (std::to_string(m_pPge->getNetwork().getServer().getPendingReliableBytes(player.m_connHandle, false)) + "/" +
                    std::to_string(m_pPge->getNetwork().getServer().getPendingUnreliableBytes(player.m_connHandle, false))).c_str()
            /*"999/9999"*/);
            break;
        case 5:
            ImGuiTextTableCurrentCellRightAdjusted(
                std::to_string(m_pPge->getNetwork().getServer().getSentButUnAckedReliableBytes(player.m_connHandle, false)).c_str()
            /*"999"*/);
            break;
        case 6:
            ImGuiTextTableCurrentCellRightAdjusted(
                std::to_string(m_pPge->getNetwork().getServer().getInternalQueueTimeUSecs(player.m_connHandle, false)).c_str()
            /*"9999"*/);
            break;
        default:
            assert(false); // crash in debug
        }
    } // end for iCol
} // drawAllPlayersDebugDataTableServer_columnLoopForPlayer()

/**
* Main logic to be called for GameInfoPage::AllPlayersDebugDataServer is selected by user (by TAB key as of v0.5).
* 
* Draws a table with all players' network debug data.
* Players are fetched from GameMode::getPlayersTable().
* Server-side only.
*/
void proofps_dd::GUI::drawAllPlayersDebugDataServer(const int& nYPosBiasToMinimapBottom)
{
    assert(m_gameInfoPageCurrent == GameInfoPage::AllPlayersDebugDataServer);

    assert(m_pNetworking && m_pNetworking->isServer());
    assert(m_pMinimap);
    assert(GameMode::getGameMode());

    static const std::vector<const char*> vecHeaderLabels = {
        "Player Name",
        "Ping",
        "Qlty NE/FE",
        "Speed\nTx/Rx (Bps)",
        "Pending\nRl/URl (Bps)",
        "UnAck'd\n(Bps)",
        "tIntQ\n(us)"
    };

    static constexpr float fTableColIndentPixels = 4.f;

    std::vector<float> vecColumnWidthsPixels;
    float fTableStartPosX;
    float fTableWidthPixels;
    float fPlayerNameColWidthPixels;
    float fTableHeightPixels;
    calculatePlayersTableGeometry(
        vecHeaderLabels,
        fTableColIndentPixels,
        vecColumnWidthsPixels,
        fTableStartPosX,
        fTableWidthPixels,
        fPlayerNameColWidthPixels,
        fTableHeightPixels
    );

    drawTableCaption(
        "Players Debug Data",
        std::min(72.f, m_pMinimap->getMinimapSizeInPixels().y) + nYPosBiasToMinimapBottom /* Vertical 2D-position where sTableCaption will be placed */,
        fTableStartPosX,
        fTableWidthPixels
    );

    /**
    * Index of first column showing client network data (e.g.ping).
    * As we don't show network data for the server player itself, we skip filling any column with
    * column index equal to or greater than this index.
    */
    static constexpr int iColNetworkDataStart = 1;

    drawPlayersTable(
        vecHeaderLabels,
        fTableColIndentPixels,
        vecColumnWidthsPixels,
        fTableStartPosX,
        fTableWidthPixels,
        fPlayerNameColWidthPixels,
        fTableHeightPixels,
        iColNetworkDataStart,
        [](const proofps_dd::PlayersTableRow& /*player*/) { return true; },
        drawAllPlayersDebugDataTableServer_columnLoopForPlayer
    );

}  // drawAllPlayersDebugDataServer()

/**
* Main logic to be called for GameInfoPage::FragTable is selected by user (by TAB key as of v0.5).
*
* Draws frag table with caption showing optional game goal status (e.g. time left).
* Players are fetched from GameMode::getPlayersTable().
* Server and client.
*/
void proofps_dd::GUI::drawGameObjectives(const int& nYPosBiasToMinimapBottom)
{
    assert(m_gameInfoPageCurrent == GameInfoPage::FragTable);

    assert(m_pNetworking);
    assert(GameMode::getGameMode());
    assert(m_pPge);
    assert(m_pMinimap);

    // TODO: BADDESIGN!
    // GameMode should do these drawings.
    // However, I cannot include GUI.h now in GameMode.
    // As also explained in PRooFPSddPGE::clientHandleGameSessionStateFromServer().

    const proofps_dd::GameMode* const pGameMode = GameMode::getGameMode();
    if (!pGameMode)
    {
        getConsole().EOLn("GUI::%s(): ERROR: pGameMode null!", __func__);
        return;
    }

    const proofps_dd::DeathMatchMode* const pDeathMatchMode = dynamic_cast<const proofps_dd::DeathMatchMode*>(pGameMode);
    if (!pDeathMatchMode)
    {
        getConsole().EOLn("GUI::%s(): ERROR: pDeathMatchMode null!", __func__);
        return;
    }

    std::string sCaption;
    if (pGameMode->isGameWon())
    {
        sCaption = "Game Ended! Waiting maximum 1 minute for server to restart ...";
    }
    else
    {
        sCaption = pGameMode->getGameModeTypeName();
        if (pGameMode->isRoundBased())
        {
            const proofps_dd::TeamRoundGameMode* const pTRG = dynamic_cast<const proofps_dd::TeamRoundGameMode*>(pGameMode);
            if (pTRG)
            {
                sCaption += " | Round Win Limit: " + std::to_string(pTRG->getRoundWinLimit());
            }
            else
            {
                sCaption += " | Round Win Limit: ???";
                getConsole().EOLn("GUI::%s(): ERROR: pTRG null!", __func__);
            }
        }
        else if (pDeathMatchMode->getFragLimit() > 0)
        {
            sCaption += " | Frag Limit: " + std::to_string(pDeathMatchMode->getFragLimit());
        }

        if (pGameMode->getTimeLimitSecs() > 0)
        {
            sCaption += " | Time Limit: " + std::to_string(pGameMode->getTimeLimitSecs()) +
                " s, Remaining: " + std::to_string(pGameMode->getTimeRemainingMillisecs() / 1000) + " s";
        }
    }

    if (m_pNetworking->isServer())
    {
        drawGameObjectivesServer(sCaption, std::min(72.f, m_pMinimap->getMinimapSizeInPixels().y) + nYPosBiasToMinimapBottom);
    }
    else
    {
        drawGameObjectivesClient(sCaption, std::min(72.f, m_pMinimap->getMinimapSizeInPixels().y) + nYPosBiasToMinimapBottom);
    }
} // drawGameObjectives()

float proofps_dd::GUI::drawClientConnectionDebugInfo(float fThisRowY)
{
    assert(m_gameInfoPageCurrent == GameInfoPage::ServerConfig);
    assert(m_pNetworking && !m_pNetworking->isServer());
    assert(m_pPge);

    drawTextHighlighted(fGameInfoPagesStartX, fThisRowY, "Client Live Network Data");

    const float fRowSizeY = m_fFontSizePxHudGeneralScaled + 1.f /* drawTextHighlighted() generates 1 px taller bg rect */;

    fThisRowY += fRowSizeY;

    static constexpr float fIndentX = 20.f;

    drawTextHighlighted(fGameInfoPagesStartX + fIndentX, fThisRowY, "Ping: " + std::to_string(m_pPge->getNetwork().getClient().getPing(true)) + " ms");

    fThisRowY += fRowSizeY;
    std::stringstream ssQuality;
    ssQuality << "Quality: near: " << std::fixed << std::setprecision(2) << m_pPge->getNetwork().getClient().getQualityLocal(false) <<
        "; far: " << m_pPge->getNetwork().getClient().getQualityRemote(false);
    drawTextHighlighted(fGameInfoPagesStartX + fIndentX, fThisRowY, ssQuality.str());

    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX,
        fThisRowY,
        "Tx Speed: " + std::to_string(std::lround(m_pPge->getNetwork().getClient().getTxByteRate(false))) +
        " Bps; Rx Speed: " + std::to_string(std::lround(m_pPge->getNetwork().getClient().getRxByteRate(false))) + " Bps");

    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX,
        fThisRowY,
        "Pending Bytes: Reliable: " + std::to_string(m_pPge->getNetwork().getClient().getPendingReliableBytes(false)) +
        "; Unreliable: " + std::to_string(m_pPge->getNetwork().getClient().getPendingUnreliableBytes(false)));

    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX,
        fThisRowY,
        "UnAck'd Bytes: " + std::to_string(m_pPge->getNetwork().getClient().getSentButUnAckedReliableBytes(false)));

    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX,
        fThisRowY,
        "Internal Queue Time: " + std::to_string(m_pPge->getNetwork().getClient().getInternalQueueTimeUSecs(false)) + " us");

    return fThisRowY;
}

/**
* Main logic to be called for GameInfoPage::ServerConfig is selected by user (by TAB key as of v0.5).
*
* Shows server configuration relevant for both client and server.
*/
void proofps_dd::GUI::drawGameServerConfig(const int& nYPosBiasToMinimapBottom)
{
    assert(m_gameInfoPageCurrent == GameInfoPage::ServerConfig);
    assert(m_pConfig);
    assert(m_pNetworking);

    const float fStartRowY = m_pMinimap->getMinimapSizeInPixels().y + nYPosBiasToMinimapBottom;
    float fThisRowY = fStartRowY;
    drawTextHighlighted(fGameInfoPagesStartX, fThisRowY, "Server Config");

    static constexpr float fIndentX = 20.f;
    const float fRowSizeY = m_fFontSizePxHudGeneralScaled + 1.f /* drawTextHighlighted() generates 1 px taller bg rect */;

    if (!m_pNetworking->isServer())
    {
        fThisRowY += fRowSizeY;
        drawTextHighlighted(fGameInfoPagesStartX + fIndentX, fThisRowY, std::string("Received: ") + (m_pConfig->isServerInfoReceived() ? "YES" : "NO"));
    }

    fThisRowY += fRowSizeY;

    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Max Framerate: ") + std::to_string(m_pConfig->getServerInfo().m_nMaxFps) + " FPS");
    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Tickrate: ") + std::to_string(m_pConfig->getServerInfo().m_nTickrate) + " Hz");
    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Min Physics Rate: ") + std::to_string(m_pConfig->getServerInfo().m_nPhysicsRateMin) + " Hz");
    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Client Update Rate: ") + std::to_string(m_pConfig->getServerInfo().m_nClientUpdateRate) + " Hz");
    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Game Mode Type: ") + std::to_string(static_cast<int>(m_pConfig->getServerInfo().m_iGameModeType)));
    fThisRowY += fRowSizeY;
    if (GameMode::isRoundBased(m_pConfig->getServerInfo().m_iGameModeType))
    {
        drawTextHighlighted(
            fGameInfoPagesStartX + fIndentX, fThisRowY,
            std::string("Round Win Limit: ") + std::to_string(m_pConfig->getServerInfo().m_nScoreLimit));
        fThisRowY += fRowSizeY;
        drawTextHighlighted(
            fGameInfoPagesStartX + fIndentX, fThisRowY,
            std::string("Round Time Limit: ") + std::to_string(m_pConfig->getServerInfo().m_nSecondaryTimeLimitSecs) + " s");
        fThisRowY += fRowSizeY;
        drawTextHighlighted(
            fGameInfoPagesStartX + fIndentX, fThisRowY,
            std::string("Round Prepare Time: ") + std::to_string(m_pConfig->getServerInfo().m_nTertiaryTimeLimitSecs) + " s");
    }
    else
    {
        drawTextHighlighted(
            fGameInfoPagesStartX + fIndentX, fThisRowY,
            std::string("Frag Limit: ") + std::to_string(m_pConfig->getServerInfo().m_nScoreLimit));
    }
    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Time Limit: ") + std::to_string(m_pConfig->getServerInfo().m_nTimeLimitSecs) + " s");
    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Attack Damage Multiplier: ") + std::to_string(
            static_cast<int>(std::lroundf(m_pConfig->getServerInfo().m_fAttackDamageMultiplier * 100))) + "%");
    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Fall Damage Multiplier: ") + std::to_string(m_pConfig->getServerInfo().m_nFallDamageMultiplier) + "x");
    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Respawn Time: ") + std::to_string(m_pConfig->getServerInfo().m_nRespawnTimeSecs) + " s");
    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Respawn Invulnerability Time: ") + std::to_string(m_pConfig->getServerInfo().m_nRespawnInvulnerabilityTimeSecs) + " s");
    
    if (GameMode::isTeamBasedGame(m_pConfig->getServerInfo().m_iGameModeType))
    {
        fThisRowY += fRowSizeY;
        drawTextHighlighted(
            fGameInfoPagesStartX + fIndentX, fThisRowY,
            std::string("Friendly Fire: ") + (m_pConfig->getServerInfo().m_bFriendlyFire ? "yes" : "no"));
    }

    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Finance: ") + (m_pConfig->getServerInfo().m_bFinance ? "yes" : "no"));

    if (m_pConfig->getServerInfo().m_bFinance)
    {
        fThisRowY += fRowSizeY;
        drawTextHighlighted(
            fGameInfoPagesStartX + fIndentX, fThisRowY,
            std::string("Market Open Duration: ") + std::to_string(m_pConfig->getServerInfo().m_nMarketOpenDurationSecs) + " s");

        fThisRowY += fRowSizeY;
        drawTextHighlighted(
            fGameInfoPagesStartX + fIndentX, fThisRowY,
            std::string("Player Initial Fiat Budget: ") + std::to_string(m_pConfig->getServerInfo().m_nPlayerInitialFiatBudget) + " USD");

        fThisRowY += fRowSizeY;
        drawTextHighlighted(
            fGameInfoPagesStartX + fIndentX, fThisRowY,
            std::string("Trading: ") + (m_pConfig->getServerInfo().m_bTrading ? "yes" : "no"));
    }

    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesStartX + fIndentX, fThisRowY,
        std::string("Pickupable Items Present: ") + (m_pConfig->getServerInfo().m_bPickupableItemsPresent ? "yes" : "no"));

    if (!m_pNetworking->isServer())
    {
        fThisRowY += 2 * fRowSizeY;
        fThisRowY = drawClientConnectionDebugInfo(fThisRowY);
    }

    fThisRowY = fStartRowY;
    const float fGameInfoPagesCol2StartX = ImGui::GetWindowSize().x * 0.5f;
    drawTextHighlighted(fGameInfoPagesCol2StartX, fThisRowY, "Resource Usage");

    fThisRowY += fRowSizeY;
    drawTextHighlighted(
        fGameInfoPagesCol2StartX + fIndentX, fThisRowY,
        std::string("BulletPool: ") + std::to_string(m_pPge->getBullets().size()) + " / " + std::to_string(m_pPge->getBullets().capacity()) + " elems (" +
        std::to_string(m_pPge->getBullets().capacityBytes()) + " Bytes)");
    fThisRowY += fRowSizeY;
    assert(m_pSmokes);
    drawTextHighlighted(
        fGameInfoPagesCol2StartX + fIndentX, fThisRowY,
        std::string("SmokePool: ") + std::to_string(m_pSmokes->size()) + " / " + std::to_string(m_pSmokes->capacity()) + " elems (" +
        std::to_string(m_pSmokes->capacityBytes()) + " Bytes)");
}

void proofps_dd::GUI::drawGameInfoPages()
{
    static const int nYPosBiasToMinimapBottom = 40; /* we need this much extra vertical padding due to the spectator mode texts on the top */
    switch (m_gameInfoPageCurrent)
    {
    case proofps_dd::GUI::GameInfoPage::FragTable:
        ImGui::PushFont(m_pImFontFragTableNonScaled);
        drawGameObjectives(nYPosBiasToMinimapBottom);
        ImGui::PopFont();
        break;
    case proofps_dd::GUI::GameInfoPage::AllPlayersDebugDataServer:
        ImGui::PushFont(m_pImFontFragTableNonScaled);
        drawAllPlayersDebugDataServer(nYPosBiasToMinimapBottom);
        ImGui::PopFont();
        break;
    case proofps_dd::GUI::GameInfoPage::ServerConfig:
        ImGui::PushFont(m_pImFontHudGeneralScaled);
        drawGameServerConfig(nYPosBiasToMinimapBottom);
        ImGui::PopFont();
        break;
    case proofps_dd::GUI::GameInfoPage::None:
        // fall-through
    case proofps_dd::GUI::GameInfoPage::COUNT:
        // fall-through
    default:
        break;
    }
}

static std::string getPlayerNameAndTeamColorByConnHandle(
    const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>& mapPlayers,
    const pge_network::PgeNetworkConnectionHandle& connHandle,
    PureColor& teamColor)
{
    const auto playerIt = mapPlayers.find(connHandle);
    if (mapPlayers.end() != playerIt)
    {
        teamColor = proofps_dd::TeamDeathMatchMode::getTeamColor(playerIt->second.getTeamId());
        return playerIt->second.getName();
    }
    teamColor = proofps_dd::TeamDeathMatchMode::getTeamColor(0);
    return "Unknown Player";
}

void proofps_dd::GUI::drawSpectatorMode(const proofps_dd::Player& player)
{
    if (isLoadingScreenVisible())
    {
        /* must be loading screen */
        return;
    }

    assert(GameMode::getGameMode());
    if (GameMode::getGameMode()->isGameWon())
    {
        return;
    }

    if (!player.isInSpectatorMode() && !player.isForcedSpectating())
    {
        return;
    }

    assert(m_pCamera);
    assert(m_pMapPlayers);

    if (m_pCamera->cameraGetSpectatingView() == CameraHandling::SpectatingView::Free)
    {
        static constexpr char* const szFreeCamViewCaption = "Spectating in Free Camera View";
        drawTextHighlighted(
            getDearImGui2DposXforWindowCenteredText(szFreeCamViewCaption),
            0,
            szFreeCamViewCaption);

        static const std::string szText2Free = std::string("Move Camera: 'WASD' keys");
        drawTextHighlighted(
            getDearImGui2DposXforWindowCenteredText(szText2Free),
            ImGui::GetCursorPos().y,
            szText2Free);
    }
    else
    {
        // players are added/deleted before each frame, and GUI as drawn at the end of each frame, so
        // in theory cameraGetPlayerConnectionHandleToFollowWhenSpectating() always returns a valid
        // conn handle if we are in SpectatingView::PlayerFollow view now, however to be safe we are
        // still checking its validity with getPlayerNameAndTeamColorByConnHandle().
        static PureColor teamColor;
        static std::string sFollowedPlayerName;
        sFollowedPlayerName =
            getPlayerNameAndTeamColorByConnHandle(
                *m_pMapPlayers,
                m_pCamera->cameraGetPlayerConnectionHandleToFollowWhenSpectating(),
                teamColor);
        static std::string sPlayerFollowViewCaption;
        sPlayerFollowViewCaption = std::string("Spectating: ") + sFollowedPlayerName;

        drawTextHighlighted(getDearImGui2DposXforWindowCenteredText(sPlayerFollowViewCaption), 0, "Spectating: ");
        ImGui::SameLine(0.f, 0.f);
        ImGui::PushStyleColor(ImGuiCol_Text, getImVec4fromPureColor(teamColor));
        drawTextHighlighted(ImGui::GetCursorPos().x, ImGui::GetCursorPos().y, sFollowedPlayerName);
        ImGui::PopStyleColor();

        static const std::string szText2PlayerFollow = std::string("Cycle Players: 'Strafe' keys, Mouse Left/Right Buttons");
        drawTextHighlighted(
            getDearImGui2DposXforWindowCenteredText(szText2PlayerFollow),
            ImGui::GetCursorPos().y,
            szText2PlayerFollow);
    }

    static const std::string szText3 =
        std::string("Toggle View: 'SPACE' key, Join Game: '") + GAME_INPUT_KEY_MENU_TEAMSELECTION + "' key";
    drawTextHighlighted(
        getDearImGui2DposXforWindowCenteredText(szText3),
        ImGui::GetCursorPos().y,
        szText3);

    if (GameMode::getGameMode()->isRespawnAllowedAfterDie() &&
        (m_pCamera->cameraGetSpectatingView() == CameraHandling::SpectatingView::PlayerFollow))
    {
        // RFR: OPT: getPlayerNameAndTeamColorByConnHandle() should be refactored so we would not need to find player again here
        const auto playerSpectatedIt = m_pMapPlayers->find(m_pCamera->cameraGetPlayerConnectionHandleToFollowWhenSpectating());
        if (m_pMapPlayers->end() != playerSpectatedIt)
        {
            const Player& playerSpectated = playerSpectatedIt->second;
            if (playerSpectated.getHealth() <= 0)
            {
                static constexpr char* szDeadRespawnWaitText = "... Player is dead, respawning ...";

                // if we make pos variables static, they will be wrong upon changing screen resolution!

                assert(m_pPge);
                drawTextHighlighted(
                    getDearImGui2DposXforWindowCenteredText(szDeadRespawnWaitText),
                    (m_pPge->getPure().getCamera().getViewport().size.height / 2.f) - m_fFontSizePxHudGeneralScaled * 2,
                    szDeadRespawnWaitText);
            }
        }
    }
}

// GUI draw callback is invoked before GUI::initialize() loads stuff like XHair, so make sure
// handleSpectatorMode() invokes us even if we have already entered spectator mode earlier,
// until we actually set everything properly in this function.
static bool bRequireForcedInvokeHandleEnterSpectatorModeToSetLateLoadedElements = true;

void proofps_dd::GUI::handleEnterSpectatorMode(const proofps_dd::Player& /*player*/)
{
    getConsole().EOLn("GUI::%s()", __func__);

    if (m_pXHair)
    {
        m_pXHair->setRelativeScaling(0.5f);
        bRequireForcedInvokeHandleEnterSpectatorModeToSetLateLoadedElements = false;
    }

    //if (bRequireForcedInvokeHandleEnterSpectatorModeToSetLateLoadedElements)
    //{
    //    getConsole().EOLn("GUI::%s(): will need to be invoked later again due to uninitialized elements!", __func__);
    //}
    //else
    //{
    //    getConsole().EOLn("GUI::%s(): finally no need to be invoked later again!", __func__);
    //}
}

void proofps_dd::GUI::handleExitSpectatorMode(const proofps_dd::Player& /*player*/)
{
    getConsole().EOLn("GUI::%s()", __func__);
}

void proofps_dd::GUI::handleSpectatorMode(const proofps_dd::Player& player)
{
    static bool bPrevFrameSpectator = false;

    if ((player.isInSpectatorMode() || player.isForcedSpectating()) &&
        (!bPrevFrameSpectator || bRequireForcedInvokeHandleEnterSpectatorModeToSetLateLoadedElements))
    {
        handleEnterSpectatorMode(player);
    }
    else if (!player.isInSpectatorMode() && !player.isForcedSpectating() && bPrevFrameSpectator)
    {
        handleExitSpectatorMode(player);
    }

    if (!m_bShowCountdownTimerForRespawnOrForcedSpectating)
    {
        drawSpectatorMode(player);
    }

    bPrevFrameSpectator = player.isInSpectatorMode() || player.isForcedSpectating();
}

bool proofps_dd::GUI::init2dObjects(const float& fScalingFactor)
{
    // make the xhair earlier than the loading screen, so whenever loading screen is visible, xhair stays behind it!
    // this is needed because it is not trivial when to show/hide the xhair for the server.
    m_pXHair = new XHair(*m_pPge);
    if (!m_pXHair)
    {
        getConsole().EOLn("GUI::%s(): m_pXHair failed!", __func__);
        return false;
    }

    m_pMinimap = new Minimap(*m_pPge, *m_pMaps, *m_pMapPlayers);
    if (!m_pMinimap)
    {
        getConsole().EOLn("GUI::%s(): m_pMinimap failed!", __func__);
        return false;
    }

    m_pEventsDeathKill = new DeathKillEventLister();
    m_pEventsItemPickup = new EventLister(5 /* time limit secs */, 10 /* event count limit */);
    m_pEventsPlayerInventoryChange = new EventLister(3 /* time limit secs */, 3 /* event count limit */, Orientation::Horizontal);
    m_pEventsPlayerHpChange = new EventLister(3 /* time limit secs */, 3 /* event count limit */, Orientation::Horizontal);
    m_pEventsPlayerApChange = new EventLister(3 /* time limit secs */, 3 /* event count limit */, Orientation::Horizontal);
    m_pEventsPlayerFiatMoneyChange = new EventLister(3 /* time limit secs */, 3 /* event count limit */, Orientation::Horizontal);
    m_pEventsPlayerAmmoChange = new EventLister(3 /* time limit secs */, 3 /* event count limit */, Orientation::Horizontal);
    m_pEventsServer = new ServerEventLister();

    if (!m_pEventsDeathKill || !m_pEventsItemPickup || !m_pEventsPlayerInventoryChange ||
        !m_pEventsPlayerHpChange || !m_pEventsPlayerApChange || !m_pEventsPlayerAmmoChange || !m_pEventsServer)
    {
        getConsole().EOLn("GUI::%s(): creating an event lister failed!", __func__);
        return false;
    }

    if (!m_pSlidingProof88Laugh.createPureObject(
        m_pPge->getPure().getTextureManager(),
        m_pPge->getPure().getObject3DManager(),
        (std::string(proofps_dd::GAME_TEXTURES_DIR) + "proof88-laugh-mirrored-size256.bmp").c_str()))
    {
        getConsole().EOLn("GUI::%s(): ERROR: failed to create m_pSlidingProof88Laugh!", __func__);
        return false;
    }
    m_pSlidingProof88Laugh.setBlendFuncs(PURE_SRC_ALPHA, PURE_ONE_MINUS_SRC_ALPHA);
    m_pSlidingProof88Laugh.getMaterial()->getTexture()->setTextureWrappingMode(PURE_TW_REPEAT, PURE_TW_MIRRORED_REPEAT);
    m_pSlidingProof88Laugh.setTimeoutInWaitingState(5000);
    m_pSlidingProof88Laugh.loadSoundForSlidingIn(m_pPge->getAudio(), (std::string(proofps_dd::GAME_AUDIO_DIR) + "player/PR00F_20060606_220744.wav").c_str());

    // create loading screen AFTER we created the xhair because otherwise in some situations the xhair
    // might appear ABOVE the loading screen ... this is still related to the missing PURE feature: custom Z-ordering of 2D objects.
    // This bg plane is used to cover game objects such as map, players, etc.,
    // so we can refresh the screen without showing those, for example to refresh progress bar during loading.
    m_pObjLoadingScreenBg = m_pPge->getPure().getObject3DManager().createPlane(
        m_pPge->getPure().getCamera().getViewport().size.width,
        m_pPge->getPure().getCamera().getViewport().size.height);
    if (!m_pObjLoadingScreenBg)
    {
        getConsole().EOLn("GUI::%s(): m_pObjLoadingScreenBg failed!", __func__);
        return false;
    }
    m_pObjLoadingScreenBg->SetStickedToScreen(true);
    m_pObjLoadingScreenBg->SetDoubleSided(true);
    m_pObjLoadingScreenBg->SetTestingAgainstZBuffer(false);
    m_pObjLoadingScreenBg->SetLit(false);
    PureTexture* const pTexBlack = m_pPge->getPure().getTextureManager().createFromFile(
        (std::string(proofps_dd::GAME_TEXTURES_DIR) + "black.bmp").c_str());
    m_pObjLoadingScreenBg->getMaterial().setTexture(pTexBlack);

    // Logo img size should have an upper limit, otherwise it looks blurry in big window!
    const auto fLoadingScreenLogoImgWidth = std::min(825.f, m_pPge->getPure().getCamera().getViewport().size.width * 0.8f);
    m_pObjLoadingScreenLogoImg = m_pPge->getPure().getObject3DManager().createPlane(
        fLoadingScreenLogoImgWidth,
        (fLoadingScreenLogoImgWidth * 0.5f) * 0.5f);
    if (!m_pObjLoadingScreenLogoImg)
    {
        getConsole().EOLn("GUI::%s(): m_pObjLoadingScreenLogoImg failed!", __func__);
        return false;
    }
    m_pObjLoadingScreenLogoImg->getPosVec().SetY(
        (m_pPge->getPure().getCamera().getViewport().size.height / 2) - (m_pObjLoadingScreenLogoImg->getSizeVec().getY() / 2));
    m_pObjLoadingScreenLogoImg->SetStickedToScreen(true);
    m_pObjLoadingScreenLogoImg->SetDoubleSided(true);
    m_pObjLoadingScreenLogoImg->SetTestingAgainstZBuffer(false);
    m_pObjLoadingScreenLogoImg->SetLit(false);
    PureTexture* const pTexLoadingScreenLogoImg = m_pPge->getPure().getTextureManager().createFromFile(
        (std::string(proofps_dd::GAME_TEXTURES_DIR) + "PRooFPS-dd-logo.bmp").c_str());
    m_pObjLoadingScreenLogoImg->getMaterial().setTexture(pTexLoadingScreenLogoImg);

    // note that setRelativeScaling() called with weapon accuracy also has impact on the general scaling so lerp() values
    // there should be also adjusted if we modify base scaling here!
    m_pXHair->setBaseScaling(fScalingFactor * 1.5f);
    m_pSlidingProof88Laugh.setScaling(fScalingFactor);
    m_pSlidingProof88Laugh.getScreenStartPos().x = m_pPge->getPure().getWindow().getClientWidth() / 2.f +
        m_pSlidingProof88Laugh.getPureObject()->getScaledSizeVec().getX() / 2.f;
    m_pSlidingProof88Laugh.getScreenStartPos().y = m_pPge->getPure().getWindow().getClientHeight() / -2.f +
        m_pSlidingProof88Laugh.getPureObject()->getScaledSizeVec().getY() / 2.f;
    m_pSlidingProof88Laugh.getScreenFinishPos().x = m_pSlidingProof88Laugh.getScreenStartPos().x -
        m_pSlidingProof88Laugh.getPureObject()->getScaledSizeVec().getX();
    m_pSlidingProof88Laugh.getScreenFinishPos().y = m_pSlidingProof88Laugh.getScreenStartPos().y;

    return true;
}

bool proofps_dd::GUI::initFonts(const float& fScalingFactor)
{
    // somehow we should use both the width and height of display resolution but I'm not sure exactly how.
    // Anyway, for now I will just use height for scaling the default font size.
    // So I used 20 px fonts for 1024x768, so any height bigger than that will use bigger than 20 px font size.
    // And under display resolution I actually mean window client size.
    m_fFontSizePxHudGeneralScaled = fDefaultFontSizePixels * fScalingFactor;
    if (m_fFontSizePxHudGeneralScaled <= 0.f)
    {
        m_fFontSizePxHudGeneralScaled = fDefaultFontSizePixels;
        getConsole().EOLn("GUI::%s(): m_fFontSizePxHudGeneralScaled was non-positive, reset to: %f", __func__, m_fFontSizePxHudGeneralScaled);
    }
    else
    {
        getConsole().OLn("GUI::%s(): m_fFontSizePxHudGeneralScaled: %f", __func__, m_fFontSizePxHudGeneralScaled);
    }

    m_fFontSizePxHudSmallerScaled = (fDefaultFontSizePixels - 4) * fScalingFactor;
    if (m_fFontSizePxHudSmallerScaled <= 0.f)
    {
        m_fFontSizePxHudSmallerScaled = fDefaultFontSizePixels - 4;
        getConsole().EOLn("GUI::%s(): m_fFontSizePxHudSmallerScaled was non-positive, reset to: %f", __func__, m_fFontSizePxHudSmallerScaled);
    }
    else
    {
        getConsole().OLn("GUI::%s(): m_fFontSizePxHudSmallerScaled: %f", __func__, m_fFontSizePxHudSmallerScaled);
    }

    m_fFontSizePxMarkdownH3Scaled = fDefaultFontSizePixels * fScalingFactor;
    if (m_fFontSizePxMarkdownH3Scaled <= 0.f)
    {
        m_fFontSizePxMarkdownH3Scaled = fDefaultFontSizePixels;
        getConsole().EOLn("GUI::%s(): m_fFontSizePxMarkdownH3Scaled was non-positive, reset to: %f", __func__, m_fFontSizePxMarkdownH3Scaled);
    }
    else
    {
        getConsole().OLn("GUI::%s(): m_fFontSizePxMarkdownH3Scaled: %f", __func__, m_fFontSizePxMarkdownH3Scaled);
    }

    m_fFontSizePxMarkdownDefaultScaled = fDefaultFontSizeMarkdownPixels * fScalingFactor;
    if (m_fFontSizePxMarkdownDefaultScaled <= 0.f)
    {
        m_fFontSizePxMarkdownDefaultScaled = fDefaultFontSizeMarkdownPixels;
        getConsole().EOLn("GUI::%s(): m_fFontSizePxMarkdownDefaultScaled was non-positive, reset to: %f", __func__, m_fFontSizePxMarkdownDefaultScaled);
    }
    else
    {
        getConsole().OLn("GUI::%s(): m_fFontSizePxMarkdownDefaultScaled: %f", __func__, m_fFontSizePxMarkdownDefaultScaled);
    }

    fEmbeddedDefaultFontSizePixelsScaled = fEmbeddedDefaultFontSizePixels * fScalingFactor;
    if (fEmbeddedDefaultFontSizePixelsScaled <= 0.f)
    {
        fEmbeddedDefaultFontSizePixelsScaled = fEmbeddedDefaultFontSizePixels;
        getConsole().EOLn("GUI::%s(): fEmbeddedDefaultFontSizePixelsScaled was non-positive, reset to: %f", __func__, fEmbeddedDefaultFontSizePixelsScaled);
    }
    else
    {
        getConsole().OLn("GUI::%s(): fEmbeddedDefaultFontSizePixelsScaled: %f", __func__, fEmbeddedDefaultFontSizePixelsScaled);
    }

    if (!ImGui::GetIO().Fonts->AddFontDefault())
    {
        getConsole().EOLn("GUI::%s(): Fonts->AddFontDefault() failed!", __func__);
        return false;
    }

    m_pImFontFragTableNonScaled = ImGui::GetIO().Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", fDefaultFontSizePixels);

    // By the time we get here, m_fFontSizePxHudGeneralScaled and m_fFontSizePxHudSmallerScaled are set according to display resolution.
    // This also means that upon windowed/fullscreen mode change, we should reinit GUI, but this is already happening.
    /*
    * Currently there is no proper font scaling in Dear ImGui, i.e. different size font needs to be built as different font.
    * See tickets:
    *  - https://github.com/ocornut/imgui/issues/797
    *  - https://github.com/ocornut/imgui/pull/3471
    *  - https://github.com/ocornut/imgui/issues/6967
    */
    m_pImFontHudGeneralScaled = ImGui::GetIO().Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", m_fFontSizePxHudGeneralScaled);

    m_pImFontHudSmallerScaled = ImGui::GetIO().Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", m_fFontSizePxHudSmallerScaled);

    if (!m_pImFontFragTableNonScaled || !m_pImFontHudGeneralScaled || !m_pImFontHudSmallerScaled)
    {
        getConsole().EOLn("GUI::%s(): Fonts->AddFontFromFileTTF() failed!", __func__);
        return false;
    }

    if (!ImGuiInitMarkdown())
    {
        getConsole().EOLn("GUI::%s(): ImGuiInitMarkdown() failed!", __func__);
        return false;
    }

    if (!ImGui::GetIO().Fonts->Build())
    {
        getConsole().EOLn("GUI::%s(): Fonts->Build() failed!", __func__);
        return false;
    }

    m_pPge->getPure().getUImanager().setDefaultFontSizeLegacy(static_cast<int>(std::lroundf(m_fFontSizePxHudGeneralScaled)));

    return true;
}

/**
* Converts the given X position specified in PURE 2D coordinate system to an X position in ImGui's 2D coordinate system.
* 
* Dear ImGui coordinates are the same as OS desktop/native coordinates which means that operating with ImGui::GetMainViewport() is
* different than operating with getPure().getCamera().getViewport():
* - PURE 2D viewport (0,0) is the CENTER, and positive Y goes UPWARDS from CENTER;
* - Dear ImGui viewport (0,0) is the TOP LEFT, and positive Y goes DOWNWARDS from the TOP.
* 
* @param fPureX The input X position in PURE 2D coordinate system.
* 
* @return The X position in ImGui's 2D coordinate system equivalent to the input PURE 2D X position.
*/
float proofps_dd::GUI::getDearImGui2DposXFromPure2DposX(const float& fPureX)
{
    // considering ImGui::GetWindowSize() covering the full client area of the window
    return fPureX + ImGui::GetWindowSize().x * 0.5f;
}


/**
* Converts the given Y position specified in PURE 2D coordinate system to an Y position in ImGui's 2D coordinate system.
*
* Dear ImGui coordinates are the same as OS desktop/native coordinates which means that operating with ImGui::GetMainViewport() is
* different than operating with getPure().getCamera().getViewport():
* - PURE 2D viewport (0,0) is the CENTER, and positive Y goes UPWARDS from CENTER;
* - Dear ImGui viewport (0,0) is the TOP LEFT, and positive Y goes DOWNWARDS from the TOP.
*
* @param fPureY The input Y position in PURE 2D coordinate system.
*
* @return The Y position in ImGui's 2D coordinate system equivalent to the input PURE 2D Y position.
*/
float proofps_dd::GUI::getDearImGui2DposYFromPure2DposY(const float& fPureY)
{
    // considering ImGui::GetWindowSize() covering the full client area of the window
    return ImGui::GetWindowSize().y * 0.5f - fPureY;
}

/**
* Returns a Dear ImGui X-coordinate where the cursor should be placed for printing the given text to make it appear centered.
* 
* @param text    The text to be centered.
* @param fImGuiX Dear ImGui X-coordinate where the center of the text should be.
* 
* @return Dear ImGui X-coordinate of the left edge of the text, where the Dear ImGui cursor should be placed before printing the text, to make it appear centered.
*/
float proofps_dd::GUI::getDearImGui2DposXforCenteredText(const std::string& text, const float& fImGuiX)
{
    return fImGuiX - ImGui::CalcTextSize(text.c_str()).x * 0.5f;
}

/**
* Returns a Dear ImGui X-coordinate where the cursor should be placed for printing the given text to make it appear right-adjusted.
*
* @param text    The text to be right-adjusted.
* @param fImGuiX Dear ImGui X-coordinate where the end (right edge) of the text should be.
*
* @return Dear ImGui X-coordinate of the left edge of the text, where the Dear ImGui cursor should be placed before printing the text, to make it appear right-adjusted.
*/
float proofps_dd::GUI::getDearImGui2DposXforRightAdjustedText(const std::string& text, const float& fImGuiX)
{
    return fImGuiX - ImGui::CalcTextSize(text.c_str()).x;
}

float proofps_dd::GUI::getDearImGui2DposXforTableCurrentCellCenteredText(const std::string& text)
{
    const float fPosX = ImGui::GetCursorPosX() + (ImGui::GetColumnWidth() - ImGui::CalcTextSize(text.c_str()).x
        - ImGui::GetScrollX() /* amount of scrolling */ - /* 2 * */ ImGui::GetStyle().ItemSpacing.x) / 2.f;

    return fPosX > ImGui::GetCursorPosX() ? fPosX : ImGui::GetCursorPosX();
}

float proofps_dd::GUI::getDearImGui2DposXforTableCurrentCellRightAdjustedText(const std::string& text)
{
    const float fPosX = ImGui::GetCursorPosX() + ImGui::GetColumnWidth() - ImGui::CalcTextSize(text.c_str()).x
        - ImGui::GetScrollX() /* amount of scrolling */ - /* 2 * */ ImGui::GetStyle().ItemSpacing.x;

    return fPosX > ImGui::GetCursorPosX() ? fPosX : ImGui::GetCursorPosX();
}

float proofps_dd::GUI::getDearImGui2DposXforWindowCenteredText(const std::string& text)
{
    return getDearImGui2DposXforCenteredText(text, ImGui::GetWindowSize().x * 0.5f);
}

void proofps_dd::GUI::drawText(const float& fImGuiX, const float& fImGuiY, const std::string& text)
{
    ImGui::SetCursorPos(ImVec2(fImGuiX, fImGuiY));
    ImGui::TextUnformatted(text.c_str());
}

void proofps_dd::GUI::drawTextShadowed(const float& fImGuiX, const float& fImGuiY, const std::string& text)
{
    ImGui::SetCursorPos(ImVec2(fImGuiX + 1, fImGuiY + 1));
    // instead of TextColored(), I'm changing StyleColor + call TextUnformatted() because I dont use format string so this is faster 
    //ImGui::TextColored(ImVec4(0.0f, 0.0f, 0.0f, 1.0f), "%s", text.c_str());
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopStyleColor();
    drawText(fImGuiX, fImGuiY, text);
}

/**
* Draws a text with a filled background rectangle behind it.
* Background rectangle color is the current ImGui::GetStyle().Colors[ImGuiCol_TableHeaderBg].
* 
* Note: the drawn rectangle will be 1 px taller to the south, so if you manually position such texts close to each other vertically, it is
* recommended to add 1 px height when calculating the Y pos of the next row where you reposition the ImGui cursor.
*/
void proofps_dd::GUI::drawTextHighlighted(const float& fImGuiX, const float& fImGuiY, const std::string& text)
{
    // first we draw an invisible text so we can use its itemrect when drawing our bg rect
    ImGui::SetCursorPos(ImVec2(fImGuiX, fImGuiY));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopStyleColor();

    static const auto imClrTableHeaderBgU32 = ImGui::GetColorU32(ImGui::GetStyle().Colors[ImGuiCol_TableHeaderBg]);
    
    ImDrawList* const dl = ImGui::GetWindowDrawList();
    assert(dl);
    dl->AddRectFilled(
        ImGui::GetItemRectMin(),
        // need to enable IM_VEC2_CLASS_EXTRA macro in imconfig.h for ImVec2 operator+() to work, but not doing that for now ...
        ImVec2(
            ImGui::GetItemRectMax().x,
            ImGui::GetItemRectMax().y + 1 /* need to add 1 pixel for some reason, otherwise bottom of some chars might go under the background rect */),
        imClrTableHeaderBgU32);

    ImGui::SetCursorPos(ImVec2(fImGuiX, fImGuiY));
    ImGui::TextUnformatted(text.c_str());

    // since we draw 1 px taller bg rect above, need to reposition current Y pos to 1 px lower now
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 1);
}

/**
* Renders the given text in the current cell, with automatic shortening if cell width is not enough for the whole text.
* I dont know why Dear ImGui is not always automatically shortening too long text in cells with "..." so I made this function.
* 
* However, this function is very useful especially when shortening player names, since in case of colliding player names, server
* appends a 3-digit unique number to the end of each player name, and we can see those numbers even if name is too long, if we set
* nAppendLastNChars to 3, to be able to distinguish players with too long names!
* 
* @param text              The text to be rendered in current cell.
* @param nAppendLastNChars How many last characters of 'text' should be rendered in the cell after "..." if we are shortening. 
*/
void proofps_dd::GUI::ImGuiTextTableCurrentCellShortenedFit(const std::string& text, size_t nAppendLastNChars)
{
    if (text.empty())
    {
        return;
    }

    const auto fFullTextRequiredWidth = ImGui::CalcTextSize(text.c_str()).x;
    if (fFullTextRequiredWidth == 0.f)
    {
        assert(false); // should never happen since text is not empty
        return;
    }
    
    const auto fAvailWidthInCell = ImGui::GetContentRegionAvail().x;
    const int nFirstNCharsFitInCell = static_cast<int>(std::floor(std::min(1.f, fAvailWidthInCell / fFullTextRequiredWidth) * text.length()));
    if (nFirstNCharsFitInCell <= 0)
    {
        // can happen if column width is too small
        ImGui::TextUnformatted("#");  // even if this '#' does not fit, it should be partially rendered!
        return;
    }

    if (nFirstNCharsFitInCell == static_cast<int>(text.length()))
    {
        ImGui::TextUnformatted(text.c_str());
    }
    else
    {
        if (text.length() < nAppendLastNChars)
        {
            ImGui::TextUnformatted("#");  // even if this '#' does not fit, it should be partially rendered!
            return;
        }

        const std::string sShortenedTextDottedEnd = std::string("...") + text.substr(text.length() - nAppendLastNChars);
        const auto fShortenedDottedTextEndRequiredWidth = ImGui::CalcTextSize(sShortenedTextDottedEnd.c_str()).x;
        if (fShortenedDottedTextEndRequiredWidth == 0.f)
        {
            assert(false); // should never happen since text is not empty
            return;
        }
        if (fShortenedDottedTextEndRequiredWidth >= fFullTextRequiredWidth)
        {
            // might happen if text end is something like "   ..." or "      " (only spaces)
            ImGui::TextUnformatted(text.c_str());
            return;
        }
        if (fAvailWidthInCell < fShortenedDottedTextEndRequiredWidth)
        {
            // can happen if column width is too small
            ImGui::TextUnformatted("###");  // even if this '###' does not fit, it should be partially rendered!
            return;
        }

        const int nShortenedFirstNCharsFitInCell = static_cast<int>(
            (std::floor(
                std::min(1.f, (fAvailWidthInCell - fShortenedDottedTextEndRequiredWidth) / (fFullTextRequiredWidth)) * text.length())
            ));
        const std::string sShortened = text.substr(0, nShortenedFirstNCharsFitInCell) + sShortenedTextDottedEnd;
        ImGui::TextUnformatted(sShortened.c_str());
    }
} // ImGuiTextTableCurrentCellShortenedFit()

void proofps_dd::GUI::ImGuiTextTableCurrentCellCentered(const std::string& text)
{
    ImGui::SetCursorPosX(getDearImGui2DposXforTableCurrentCellCenteredText(text));
    ImGui::TextUnformatted(text.c_str());
}

void proofps_dd::GUI::ImGuiTextTableCurrentCellRightAdjusted(const std::string& text)
{
    ImGui::SetCursorPosX(getDearImGui2DposXforTableCurrentCellRightAdjustedText(text));
    ImGui::TextUnformatted(text.c_str());
}

bool proofps_dd::GUI::ImGuiInitMarkdown()
{
    ImGuiIO& io = ImGui::GetIO();

    m_pFontMarkdownH3 = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", fDefaultFontSizeMarkdownH3Pixels);
    m_pFontMarkdownH2 = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", fDefaultFontSizeMarkdownH3Pixels * 1.1f);
    m_pFontMarkdownH1 = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", fDefaultFontSizeMarkdownH3Pixels * 1.1f * 1.1f);
    m_pFontMarkdownDefault = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", fDefaultFontSizeMarkdownPixels);
    m_pFontMarkdownDefaultBold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arialbd.ttf", fDefaultFontSizeMarkdownPixels);

    m_pFontMarkdownH3Scaled = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", m_fFontSizePxMarkdownH3Scaled);
    m_pFontMarkdownH2Scaled = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", m_fFontSizePxMarkdownH3Scaled * 1.1f);
    m_pFontMarkdownH1Scaled = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", m_fFontSizePxMarkdownH3Scaled * 1.1f * 1.1f);
    m_pFontMarkdownDefaultScaled = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", m_fFontSizePxMarkdownDefaultScaled);
    m_pFontMarkdownDefaultBoldScaled = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arialbd.ttf", m_fFontSizePxMarkdownDefaultScaled);

    if (!m_pFontMarkdownH1 || !m_pFontMarkdownH2 || !m_pFontMarkdownH3 || !m_pFontMarkdownDefault || !m_pFontMarkdownDefaultBold ||
        !m_pFontMarkdownH1Scaled || !m_pFontMarkdownH2Scaled || !m_pFontMarkdownH3Scaled || !m_pFontMarkdownDefaultScaled || !m_pFontMarkdownDefaultBoldScaled)
    {
        getConsole().EOLn("GUI::%s(): Fonts->AddFontFromFileTTF() failed!", __func__);
        return false;
    }

    // You can make your own Markdown function with your prefered string container and markdown config.
    // > C++14 can use ImGui::MarkdownConfig mdConfig{ LinkCallback, NULL, ImageCallback, ICON_FA_LINK, { { H1, true }, { H2, true }, { H3, false } }, NULL };
    m_mdConfig.linkCallback = ImGuiMarkdownLinkCb;
    m_mdConfig.tooltipCallback = NULL;
    m_mdConfig.imageCallback = ImGuiMarkdownImageCb;
    //m_mdConfig.linkIcon = ICON_FA_LINK;
    m_mdConfig.headingFormats[0] = { m_pFontMarkdownH1, true };
    m_mdConfig.headingFormats[1] = { m_pFontMarkdownH2, true };
    m_mdConfig.headingFormats[2] = { m_pFontMarkdownH3, false };
    m_mdConfig.userData = NULL;
    m_mdConfig.formatCallback = ImGuiMarkdownFormatCb;

    return true;
}

void proofps_dd::GUI::ImGuiMarkdownLinkCb(ImGui::MarkdownLinkCallbackData data_)
{
    const std::string url(data_.link, data_.linkLength);
    if (!data_.isImage)
    {
        openUrlInBrowser(url.c_str());
    }
}

ImGui::MarkdownImageData proofps_dd::GUI::ImGuiMarkdownImageCb(ImGui::MarkdownLinkCallbackData /*data_*/)
{
    // In your application you would load an image based on data_ input. Here we just use the imgui font texture.
    ImTextureID image = ImGui::GetIO().Fonts->TexID;
    // > C++14 can use ImGui::MarkdownImageData imageData{ true, false, image, ImVec2( 40.0f, 20.0f ) };
    ImGui::MarkdownImageData imageData;
    imageData.isValid = true;
    imageData.useLinkCallback = false;
    imageData.user_texture_id = image;
    imageData.size = ImVec2(40.0f, 20.0f);

    // For image resize when available size.x > image width, add
    ImVec2 const contentSize = ImGui::GetContentRegionAvail();
    if (imageData.size.x > contentSize.x)
    {
        float const ratio = imageData.size.y / imageData.size.x;
        imageData.size.x = contentSize.x;
        imageData.size.y = contentSize.x * ratio;
    }

    return imageData;
}

// TODO: in the future if we want to use the scaled markdown fonts, we need to create a separate Cb specifically
// for using the scaled fonts instead
void proofps_dd::GUI::ImGuiMarkdownFormatCb(const ImGui::MarkdownFormatInfo& markdownFormatInfo_, bool start_)
{
    // Call the default first so any settings can be overwritten by our implementation.
    // Alternatively could be called or not called in a switch statement on a case by case basis.
    // See defaultMarkdownFormatCallback definition for furhter examples of how to use it.
    
    switch (markdownFormatInfo_.type)
    {
    case ImGui::MarkdownFormatType::NORMAL_TEXT:
    case ImGui::MarkdownFormatType::UNORDERED_LIST:
        if (start_)
        {
            ImGui::PushFont(m_pFontMarkdownDefault);
        }
        else
        {
            ImGui::PopFont();
        }
        break;
    case ImGui::MarkdownFormatType::EMPHASIS:
        // bold text
        // note: *normal emphasis* and **strong emphasis** can be also differentiated, see it in defaultMarkdownFormatCallback()
        if (start_)
        {
            ImGui::PushFont(m_pFontMarkdownDefaultBold);
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertFloat4ToU32({ 1.f, 1.f, 0.f, 1.f }));
        }
        else
        {
            ImGui::PopStyleColor();
            ImGui::PopFont();
        }
        break;
    case ImGui::MarkdownFormatType::LINK:
    {
        // links to local anchors don't work here so we should not render them as links, so first
        // check if this is link to local anchor?
        bool bRenderAsLink = false;
        if (markdownFormatInfo_.text)
        {
            const char* const pClosingSquareBracket = strstr(markdownFormatInfo_.text, "]");
            if (pClosingSquareBracket)
            {
                const char* const pOpeningRoundBracket = strstr(pClosingSquareBracket, "(");
                if (pOpeningRoundBracket && (*(pOpeningRoundBracket + 1) != '#'))
                {
                    bRenderAsLink = true;
                }
            }
        }

        if (bRenderAsLink)
        {
            // copied colors from ImGui::TextHyperLink()
            const ImU32 linkColor = ImGui::ColorConvertFloat4ToU32({ 0.4f, 0.6f, 0.8f, 1.f });
            const ImU32 linkHoverColor = ImGui::ColorConvertFloat4ToU32({ 1.f, 1.f, 1.f, 1.f });
            if (start_)
            {
                ImGui::PushFont(m_pFontMarkdownDefault);
                if (markdownFormatInfo_.itemHovered)
                {
                    ImGui::PushStyleColor(ImGuiCol_Text, linkHoverColor);
                }
                else
                {
                    ImGui::PushStyleColor(ImGuiCol_Text, linkColor);
                }
            }
            else
            {
                ImGui::PopStyleColor();
                ImGui::PopFont();
                if (markdownFormatInfo_.itemHovered)
                {
                    ImGui::UnderLine(linkHoverColor);
                }
                else
                {
                    ImGui::UnderLine(linkColor);
                }
            }
        }
        else
        {
            if (start_)
            {
                ImGui::PushFont(m_pFontMarkdownDefault);
            }
            else
            {
                ImGui::PopFont();
            }
        }
    }
        break;
    default:
        ImGui::defaultMarkdownFormatCallback(markdownFormatInfo_, start_);
    }
}

void proofps_dd::GUI::ImGuiRenderMarkdown(const std::string& markdown_)
{
    ImGui::Markdown(markdown_.c_str(), markdown_.length(), m_mdConfig);
}

proofps_dd::GUI::GUI()
{

}

proofps_dd::GUI::~GUI()
{
    shutdown();
}
