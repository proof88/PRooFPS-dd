#pragma once

/*
    ###################################################################################
    GUI.h
    GUI for PRooFPS-dd
    Made by PR00F88, West Whiskhyll Entertainment
    2024
    ###################################################################################
*/

#include <functional>
#include <string>

#include "CConsole.h"

#include "PGE.h"

#include "Config.h"
#include "CameraHandling.h"
#include "DeathKillEventLister.h"
#include "GameMode.h"
#include "Maps.h"
#include "Minimap.h"
#include "Networking.h"
#include "Player.h"
#include "PureObject3dInOutSlider.h"
#include "ServerEventLister.h"
#include "Smoke.h"
#include "Sounds.h"
#include "XHair.h"

// PGE has, but here in application we dont have imconfig.h thus we should not try including it!
#define IMGUI_DISABLE_INCLUDE_IMCONFIG_H
#include "imgui.h"  // ImFont, ImVec4

#include "imgui_markdown.h"  // ImGui::MarkdownFormatInfo, etc.

namespace proofps_dd
{

    class PlayerHandling;

    class GUI
    {
    public:

        enum class MainMenuState
        {
            None,       /* Menu is not displayed (we are in-game) */
            Main,
            CreateGame,
            JoinGame,
            Settings,
            MapEditor,
            About,
            Exiting     /* User requested closing the app */
        };

        enum class InGameMenuState
        {
            None,
            Welcome_TeamSelect_Spectator,
            ServerAdmin,
            Buy
        };

        /** As of v0.5, values are looped by pressing TAB in-game. */
        enum class GameInfoPage
        {
            None,
            FragTable,
            AllPlayersDebugDataServer,
            ServerConfig,
            COUNT
        };

        enum class BuyMenuPage
        {
            None,
            Buy,
            Services,
            COUNT
        };

        enum class BuyMenuServiceAction
        {
            None,
            SendMoney,
            PutBounty,
            BuyFrag,
            COUNT
        };

        struct BuyMenuEntry
        {
            std::string m_sLabel;
            std::string m_sKeyToWpnMgr;
            ImGuiKey_ m_eKeyCode;
            MapItemType m_itemType;
        };

        static proofps_dd::GUI::BuyMenuPage getBuyMenuSubMenu(
            const pge_network::PgePacket& pkt);

        static constexpr char* CVAR_GUI_MAINMENU = "gui_mainmenu";

        static GUI& getGuiInstance(
            PGE& pge,
            proofps_dd::CameraHandling& camera,
            proofps_dd::Config& config,
            proofps_dd::Maps& maps,
            proofps_dd::Networking& networking,
            std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>& mapPlayers,
            proofps_dd::PlayerHandling& playerHandling,
            const PgeObjectPool<proofps_dd::Smoke>& smokes,
            proofps_dd::Sounds& sounds);   /**< Gets the singleton instance. */

        static const char* getLoggerModuleName();
        static CConsole& getConsole();
        
        static ImVec4 getImVec4fromPureColor(const PureColor& pureColor);

        // ---------------------------------------------------------------------------

        void initialize();
        void shutdown();

        /* Main Menu Handling */

        const MainMenuState& getMainMenuState() const;

        /* In-Game Menu Handling */

        /*
        * As of Oct 2025, we have the following dependency between PRooFPSddPGE, GameMode, GUI, Maps and PlayerHandling:
        * - GameMode and Maps don't depend on anything,
        * - GUI uses GameMode and Maps,
        * - PlayerHandling uses GameMode, GUI and Maps,
        * - PRooFPSddPGE uses all.
        * Since serverRestartGame() is implemented in PRooFPSddPGE, we cannot invoke it from GUI, and since
        * serverRestartGame() uses GameMode, GUI, Maps and PlayerHandling, it would lead to cyclic dependency
        * anyway to move that function to some other class from PRooFPSddPGE, therefore the easiest solution is to
        * have a callback registered by PRooFPSddPGE in GUI so GUI can simply invoke it without dependency on PRooFPSddPGE's dependencies.
        */
        using ServerRestartGameCallback = std::function<void()>;
        static void setServerSoftRestartGameCallback(ServerRestartGameCallback cb);
        static void setServerHardRestartGameCallback(ServerRestartGameCallback cb);

        const InGameMenuState& getInGameMenuState() const;
        static void hideInGameMenu();
        static bool showHideInGameTeamSelectMenu();
        static void showInGameTeamSelectMenu();
        static bool showHideInGameBuyMenu();
        static bool showAndLoopBuyMenuPages();
        static void showMandatoryGameModeConfigMenu();
        static void showMandatoryGameModeConfigMenuOnlyIfGameModeIsNotYetConfiguredForCurrentPlayer();
        static bool showHideInGameServerAdminMenu();

        /**
        * Primarily for main menu control, but shall reset any other menu as well.
        * Typical use cases:
        *  - bExitingFromGameSession is false: init at startup,
        *  - bExitingFromGameSession is true : disconnecting from current game session.
        * 
        * Behavior depends on CVAR_GUI_MAINMENU as well:
        *  - if true : MainMenuState::Main will be selected.
        *  - if false: MainMenuState::None or MainMenuState::Exiting will be selected, depending on bExitingFromGameSession.
        */
        void resetMenuStates(bool bExitingFromGameSession);

        /* Misc */

        static void showLoadingScreen(
            int nProgress,
            const std::string& sMapFilename);
        static void hideLoadingScreen();
        static bool isLoadingScreenVisible();
        static bool showBgWithLogo();
        static bool hideBgWithLogo();
        XHair* getXHair();
        Minimap* getMinimap();
        DeathKillEventLister* getDeathKillEvents();
        EventLister<>* getItemPickupEvents();
        EventLister<>* getPlayerInventoryChangeEvents();
        EventLister<>* getPlayerHpChangeEvents();
        EventLister<>* getPlayerApChangeEvents();
        EventLister<>* getPlayerFiatMoneyChangeEvents();
        EventLister<>* getPlayerAmmoChangeEvents();
        ServerEventLister* getServerEvents();
        static void showGameObjectives();
        static void hideGameObjectives();
        static void showAndLoopGameInfoPages();

        static void textForNextFrame(const std::string& s, int nPureX, int nPureY);
        static void textPermanent(const std::string& s, int nPureX, int nPureY);

        void showCountdownTimerForRespawnOrForcedSpectating(
            const Player* const pKillerPlayer);
        void hideCountdownTimerForRespawnOrForcedSpectating();
        bool isVisible_CountdownTimerForRespawnOrForcedSpectating() const;
        void fastForwardCountdownTimerForRespawnOrForcedSpectating(
            std::chrono::milliseconds::rep byMillisecs);

        void updateNonDearImGuiElements();
        PureObject3dInOutSlider& getSlidingProof88Laugh();

        bool sendWeaponBuyRequestToServer(
            const proofps_dd::Player& player,
            const Weapon& wpn);

    protected:

    private:

        static PGE* m_pPge;
        static CameraHandling* m_pCamera;
        static Config* m_pConfig;
        static Maps* m_pMaps;
        static Networking* m_pNetworking;
        static std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>* m_pMapPlayers;
        static PlayerHandling* m_pPlayerHandling;
        static const PgeObjectPool<proofps_dd::Smoke>* m_pSmokes;
        static Sounds* m_pSounds;

        /* Main Menu Handling */

        static MainMenuState m_currentMenuInMainMenu;

        /* In-Game GUI elements */

        static bool m_bShowCountdownTimerForRespawnOrForcedSpectating;
        static std::chrono::time_point<std::chrono::steady_clock> m_timePlayerDied;
        static std::string m_sExtraText_CountdownTimerForRespawnOrForcedSpectating;
        static std::string m_sExtraText_2_CountdownTimerForRespawnOrForcedSpectating;
        static ImVec4 m_colorExtraText_CountdownTimerForRespawnOrForcedSpectating;
        static bool m_bShowHealthAndArmor;

        /* In-Game Menu Handling */

        static ServerRestartGameCallback m_cbServerSoftRestartGame;
        static ServerRestartGameCallback m_cbServerHardRestartGame;
        static InGameMenuState m_currentMenuInInGameMenu;
        static std::vector<BuyMenuEntry> m_vecBuyMenuEntries;
        static const Weapon* m_wpnShowDetail;
        static MapItemType m_mapItemTypeShowDetail;
        static BuyMenuPage m_buyMenuPageCurrent;
        static std::string m_playersListForMoneySendComboBox;
        static int m_iSelectedItemPlayersListForMoneySendComboBox;
        static int m_nAmountForMoneySend;
        static std::string m_playersListForBountyPutComboBox;
        static int m_iSelectedItemPlayersListForBountyPutComboBox;
        static int m_nAmountForPutBounty;

        /* Misc */

        static XHair* m_pXHair;
        static Minimap* m_pMinimap;
        static DeathKillEventLister* m_pEventsDeathKill;
        static EventLister<>* m_pEventsItemPickup;
        static EventLister<>* m_pEventsPlayerInventoryChange;
        static EventLister<>* m_pEventsPlayerHpChange;
        static EventLister<>* m_pEventsPlayerApChange;
        static EventLister<>* m_pEventsPlayerFiatMoneyChange;
        static EventLister<>* m_pEventsPlayerAmmoChange;
        static ServerEventLister* m_pEventsServer;
        static PureObject3D* m_pObjLoadingScreenBg;
        static PureObject3D* m_pObjLoadingScreenLogoImg;
        static std::string m_sAvailableMapsListForForceSelectComboBox;
        static PureObject3dInOutSlider m_pSlidingProof88Laugh;

        static ImFont* m_pImFontFragTableNonScaled;
        static ImFont* m_pImFontHudGeneralScaled;
        static ImFont* m_pImFontHudSmallerScaled;
        static float m_fScalingFactor;
        static float m_fFontSizePxHudGeneralScaled;
        static float m_fFontSizePxHudSmallerScaled;
        static float fEmbeddedDefaultFontSizePixelsScaled;

        /* Markdown Rendering */

        static float m_fFontSizePxMarkdownH3Scaled;
        static float m_fFontSizePxMarkdownDefaultScaled;

        static ImGui::MarkdownConfig m_mdConfig;
        // non-scaled versions for main menu
        static ImFont* m_pFontMarkdownDefault;
        static ImFont* m_pFontMarkdownDefaultBold;
        static ImFont* m_pFontMarkdownH1;
        static ImFont* m_pFontMarkdownH2;
        static ImFont* m_pFontMarkdownH3;
        // scaled versions for in-game menu stuff
        static ImFont* m_pFontMarkdownDefaultScaled;
        static ImFont* m_pFontMarkdownDefaultBoldScaled;
        static ImFont* m_pFontMarkdownH1Scaled;
        static ImFont* m_pFontMarkdownH2Scaled;
        static ImFont* m_pFontMarkdownH3Scaled;

        static GameInfoPage m_gameInfoPageCurrent;

        // ---------------------------------------------------------------------------

        /* Main Menu Handling */

        static void addHintToItem(const char* szHint);
        static void addHintToItem(const float& fImGuiX, const float& fImGuiY, const char* szHint);
        static void addHintToItemByCVar(std::string& sHint, const PGEcfgVariable& cvar);
        static float calcContentStartY(const float& fContentHeight, const float& fRemainingSpaceY);
        static void drawMainMenu(const float& fRemainingSpaceY);
        static float drawPlayerNameInputBox();
        static void drawCreateGameServerMapSelection();
        static void drawTabCreateGameServerSettings();
        static void drawTabCreateGameServerTweaks();
        static void drawCreateGameMenu(const float& fRemainingSpaceY);
        static void drawJoinGameMenu(const float& fRemainingSpaceY);
        static void drawTabWeaponSettings();
        static void drawTabMiscSettings();
        static void showConfigApplyAndRestartDialogBox(PGEcfgVariable& cvar, const std::string& sPopupId);
        static void drawSettingsMenu(const float& fRemainingSpaceY);
        static void drawTab_AboutMenu_GeneralInfo();
        static void drawTab_AboutMenu_VersionHistory(const float& fContentHeightLeft);
        static void drawTab_AboutMenu_License(const float& fContentHeightLeft);
        static void drawTab_AboutMenu_3rdPartyAssets(const float& fContentHeightLeft);
        static void drawAboutMenu(const float& fRemainingSpaceY);
        static void drawWindowForMainMenu();

        /* In-Game GUI elements */

        static void drawCountdownTimerForRespawnOrForcedSpectating();
        static void drawXHairHoverText();
        static void drawXHairAboveText();
        static void updateXHair();
        static void drawCurrentPlayerInfo(const proofps_dd::Player& player);
        static int getEarliestTimeExpirationSeconds();
        static void drawGameModeBasicStuff(const proofps_dd::Player& currentPlayer);
        static void updateDeathKillEvents();
        static void updateItemPickupEvents();
        static void updatePlayerHpChangeEvents();
        static void updatePlayerApChangeEvents();
        static void updatePlayerFiatMoneyChangeEvents();
        static void updatePlayerAmmoChangeEvents();
        static void updatePlayerInventoryChangeEvents();
        static void updateServerEvents();
        
        static void calculatePlayerNameColWidthAndTableWidthPixels(
            float& fTableWidthPixels,
            float& fPlayerNameColWidthPixels,
            float fPlayerNameColReqWidthPixels,
            const float& fTableColIndentPixels,
            const float& fColsTotalWidthAfterPlayerNameCol);
        static void calculatePlayersTableGeometry(
            const std::vector<const char*>& vecHeaderLabels,
            const float& fTableColIndentPixels,
            std::vector<float>& vecColumnWidthsPixels,
            float& fTableStartPosX,
            float& fTableWidthPixels,
            float& fPlayerNameColWidthPixels,
            float& fTableHeightPixels);
        static void drawFragTable_columnLoopForPlayer(
            const proofps_dd::PlayersTableRow& player,
            const std::vector<const char*>& vecHeaderLabels,
            const int& iColNetworkDataStart);
        static void drawTableCaption(
            const std::string& sTableCaption,
            const float& fStartPosY,
            const float& fTableStartPosX,
            const float& fTableWidthPixels);

        static void drawTableCaptionColored(
            const std::string& sTableCaption,
            const float& fStartPosY,
            const float& fTableStartPosX,
            const float& fTableWidthPixels,
            const ImVec4& color);
        
        /**
        * See explanation at GUI::drawPlayersTable().
        */
        typedef std::function<
            void(
                const proofps_dd::PlayersTableRow& player,
                const std::vector<const char*>& vecHeaderLabels,
                const int& iColNetworkDataStart
                )> CbColumnLoopForPlayerFunc;
        
        /**
        * See explanation at GUI::drawPlayersTable().
        */
        typedef std::function<
            bool(
                const proofps_dd::PlayersTableRow& player
                )> CbIsPlayerValidForCurrentRowFunc;

        static void drawPlayersTable(
            const std::vector<const char*>& vecHeaderLabels,
            const float& fTableColIndentPixels,
            const std::vector<float>& vecColumnWidthsPixels,
            const float& fTableStartPosX,
            const float& fTableWidthPixels,
            const float& fPlayerNameColWidthPixels,
            const float& fTableHeightPixels,
            const int& iColNetworkDataStart,
            CbIsPlayerValidForCurrentRowFunc cbIsPlayerValidForCurrentRowFunc,
            CbColumnLoopForPlayerFunc cbColumnLoopForPlayerFunc);
        static void drawFragTable(
            const std::string& sCaption,
            const float& fStartPosY,
            const std::vector<const char*>& vecHeaderLabels,
            const int& iColNetworkDataStart);
        
        static void drawGameObjectivesServer(const std::string& sCaption, const float& fStartPosY);
        static void drawGameObjectivesClient(const std::string& sCaption, const float& fStartPosY);
        
        static void drawAllPlayersDebugDataTableServer_columnLoopForPlayer(
            const proofps_dd::PlayersTableRow& player,
            const std::vector<const char*>& vecHeaderLabels,
            const int& iColNetworkDataStart);
        static void drawAllPlayersDebugDataServer(const int& nYPosBiasToMinimapBottom);
        
        static void drawGameObjectives(const int& nYPosBiasToMinimapBottom);
        static float drawClientConnectionDebugInfo(float fThisRowY);
        static void drawGameServerConfig(const int& nYPosBiasToMinimapBottom);
        static void drawGameInfoPages();

        static void drawSpectatorMode(const proofps_dd::Player& player);
        static void handleEnterSpectatorMode(const proofps_dd::Player& player);
        static void handleExitSpectatorMode(const proofps_dd::Player& player);
        static void handleSpectatorMode(const proofps_dd::Player& player);

        /* In-Game Menu Handling */

        static void drawInGameWelcomeTeamSelectSpectatorMenu(
            const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer);
        static void drawInGameServerAdminMenu();
        static void drawWeaponDetails(
            float fBeginX,
            float fBeginY,
            const Weapon& wpn,
            const proofps_dd::MapItemType& mit,
            const proofps_dd::Player& player);
        static void drawNonWeaponItemDetails(
            float fBeginX,
            float fBeginY,
            const proofps_dd::MapItemType& mit,
            const proofps_dd::Player& player);
        static float proofps_dd::GUI::buildBuyMenuEntries(
            const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer);
        static bool initBuyMenuPkt(
            pge_network::PgePacket& pkt,
            const BuyMenuPage& eInGameSubMenu);
        static bool processBuyMenuBuyPageSelectedItemType(
            const int& eBuyingItemType,
            const proofps_dd::Player& player);
        static void drawInGameBuyMenuBuyPage(
            const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer);
        static void cleanInGameBuyMenu();
        static void updateSendMoneyRecipientCombobox(
            const Player& currentPlayer);
        static void updatePutBountyTargetCombobox(
            const Player& currentPlayer);
        static void drawBuyMenuServicesPageSendMoneyRows(
            const float& fBeginPosX,
            const float& fBtnWidth,
            const float& fBtnHeight,
            const float& fWindowWidth,
            BuyMenuServiceAction& eServiceAction,
            const Player& currentPlayer);
        static void drawBuyMenuServicesPagePutBountyRows(
            const float& fBeginPosX,
            const float& fBtnWidth,
            const float& fBtnHeight,
            const float& fWindowWidth,
            BuyMenuServiceAction& eServiceAction,
            const Player& currentPlayer);
        static void drawBuyMenuServicesPageBuyFragRows(
            const float& fBeginPosX,
            const float& fBtnWidth,
            const float& fBtnHeight,
            const float& fWindowWidth,
            BuyMenuServiceAction& eServiceAction,
            const Player& currentPlayer);
        static BuyMenuServiceAction getBuyMenuServicesPageSelectedAction(
            const float& fBeginPosX,
            const float& fBtnWidth,
            const float& fBtnHeight,
            const float& fWindowWidth,
            const Player& currentPlayer);
        static bool getServerSideConnHandleByComboboxItemIndex(
            int iSelectedItemPlayersListForMoneySendComboBox,
            const std::string& playersListForMoneySendComboBox,
            pge_network::PgeNetworkConnectionHandle& connHandle);
        static bool processBuyMenuServicesPageSendMoneyOrPutBounty(
            pge_network::PgePacket& pktUserInGameMenuCmd,
            const BuyMenuServiceAction& eSelectedAction,
            const int& nPrice);
        static bool processBuyMenuServicesPageBuyFrag(
            const BuyMenuServiceAction& eSelectedAction);
        static bool processBuyMenuServicesPageSelectedAction(
            const BuyMenuServiceAction& eSelectedAction, proofps_dd::Player& currentPlayer);
        static void drawInGameBuyMenuFinancialServicesPage(
            const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer);
        static void drawBuyMenuPages(
            const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer);
        static void drawInGameMenu(
            const std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>::iterator& itCurrentPlayer);

        /* Misc */

        static bool init2dObjects(const float& fScalingFactor);
        static bool initFonts(const float& fScalingFactor);
        static float getDearImGui2DposXFromPure2DposX(const float& fPureX);
        static float getDearImGui2DposYFromPure2DposY(const float& fPureY);
        static float getDearImGui2DposXforCenteredText(const std::string& text, const float& fImGuiX);
        static float getDearImGui2DposXforRightAdjustedText(const std::string& text, const float& fImGuiX);
        static float getDearImGui2DposXforTableCurrentCellCenteredText(const std::string& text);
        static float getDearImGui2DposXforTableCurrentCellRightAdjustedText(const std::string& text);
        static float getDearImGui2DposXforWindowCenteredText(const std::string& text);
        static void drawText(const float& fImGuiX, const float& fImGuiY, const std::string& text);
        static void drawTextShadowed(const float& fImGuiX, const float& fImGuiY, const std::string& text);
        static void drawTextHighlighted(const float& fImGuiX, const float& fImGuiY, const std::string& text);
        static void ImGuiTextTableCurrentCellShortenedFit(const std::string& text, size_t nAppendLastNChars = 0);
        static void ImGuiTextTableCurrentCellCentered(const std::string& text);
        static void ImGuiTextTableCurrentCellRightAdjusted(const std::string& text);

        /* Markdown Rendering */

        static bool ImGuiInitMarkdown();
        static void ImGuiMarkdownLinkCb(ImGui::MarkdownLinkCallbackData data_);
        static ImGui::MarkdownImageData ImGuiMarkdownImageCb(ImGui::MarkdownLinkCallbackData /*data_*/);
        static void ImGuiMarkdownFormatCb(const ImGui::MarkdownFormatInfo& markdownFormatInfo_, bool start_);
        static void ImGuiRenderMarkdown(const std::string& markdown_);

        static void drawDearImGuiCb(); // this needs to be static, causing a lot of other members also need to be static

        // ---------------------------------------------------------------------------

        GUI();
        ~GUI();

        GUI(const GUI&) = delete;
        GUI& operator=(const GUI&) = delete;
        GUI(GUI&&) = delete;
        GUI&& operator=(GUI&&) = delete;

    }; // class GUI

} // namespace proofps_dd
