#pragma once

/*
    ###################################################################################
    InputHandling.h
    Input handling for PRooFPS-dd
    Made by PR00F88, West Whiskhyll Entertainment
    2023
    ###################################################################################
*/

#include <map>
#include "CConsole.h"

#include "PGE.h"

#include "CameraHandling.h"
#include "Durations.h"
#include "GameMode.h"
#include "GUI.h"
#include "Maps.h"
#include "Player.h"
#include "PRooFPS-dd-packet.h"
#include "Sounds.h"
#include "WeaponHandling.h"

namespace proofps_dd
{

    class InputHandling
    {
    public:

        enum PlayerAppActionRequest
        {
            None,
            OpenedInGameMenu,
            Exit
        };

        static constexpr std::chrono::milliseconds::rep m_nKeyPressOnceWpnHandlingMinumumWaitMilliseconds = 500;
        static constexpr std::chrono::milliseconds::rep m_nKeyPressOnceJumpMinumumWaitMilliseconds = 50;
        static constexpr std::chrono::milliseconds::rep m_nKeyPressOnceToggleUseItemMinumumWaitMilliseconds = 50;
        static constexpr std::chrono::milliseconds::rep m_nKeyPressSomersaultMaximumWaitMilliseconds = 300;
        static constexpr std::chrono::milliseconds::rep m_nWeaponActionMinimumWaitMillisecondsAfterSwitch = 1000;
        static constexpr std::chrono::milliseconds::rep m_nPlayerAngleYSendIntervalMilliseconds = 100;
        static constexpr std::chrono::milliseconds::rep m_nWeaponAngleZBigChangeSendIntervalMilliseconds = 100;
        static constexpr std::chrono::milliseconds::rep m_nWeaponAngleZSmallChangeSendIntervalMilliseconds = 200;
        static constexpr float m_fWeaponAngleZBigChangeThreshold = 30.f;

        static const char* getLoggerModuleName();

        // ---------------------------------------------------------------------------

        CConsole& getConsole() const;

        InputHandling(
            PGE& pge,
            proofps_dd::Durations& durations,
            proofps_dd::GUI& gui,
            std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>& mapPlayers,
            proofps_dd::Maps& maps,
            proofps_dd::Sounds& sounds,
            proofps_dd::CameraHandling& camera);

        InputHandling(const InputHandling&) = delete;
        InputHandling& operator=(const InputHandling&) = delete;
        InputHandling(InputHandling&&) = delete;
        InputHandling&& operator=(InputHandling&&) = delete;

    protected:

        PlayerAppActionRequest clientHandleInputWhenConnectedAndSendUserCmdMoveToServer(
            proofps_dd::GameMode& gameMode,
            proofps_dd::Config& config,
            proofps_dd::Player& player,
            proofps_dd::XHair& xhair,
            const unsigned int nTickrate,
            const unsigned int nClUpdateRate,
            const unsigned int nPhysicsRateMin,
            proofps_dd::WeaponHandling& wpnHandling);

        PlayerAppActionRequest clientHandleInputWhenDisconnectedFromServer();

        bool serverHandleUserCmdMoveFromClient(
            pge_network::PgeNetworkConnectionHandle connHandleServerSide,
            const proofps_dd::MsgUserCmdFromClient& msg,
            proofps_dd::GameMode& gameMode,
            proofps_dd::WeaponHandling& wpnHandling /* this design is really bad this way */);

    private:

        static const char* getMsgAppIdName(const proofps_dd::PRooFPSappMsgId& id);
        static const size_t getLongestMsgAppIdNameLength();

        // ---------------------------------------------------------------------------

        PGE& m_pge;
        Durations& m_durations;
        proofps_dd::GUI& m_gui;
        std::map<pge_network::PgeNetworkConnectionHandle, proofps_dd::Player>& m_mapPlayers;
        Maps& m_maps;
        Sounds& m_sounds;
        proofps_dd::CameraHandling& m_camera;

        Strafe m_prevStrafe;
        Strafe m_strafe;
        bool m_bPrevAttack;
        bool m_bAttack;
        bool m_bPrevCrouch;
        bool m_bCrouch;
        bool m_bDescent;
        bool m_bPrevJump;
        bool m_bJump;
        TPureFloat m_fLastPlayerAngleYSent;
        TPureFloat m_fLastWeaponAngleZSent;

        
        void clientKeyboardWhenConnectedToServer_Spectating(
            proofps_dd::GameMode& gameMode,
            const proofps_dd::Player& player);
        PlayerAppActionRequest clientKeyboardWhenConnectedToServer(
            proofps_dd::GameMode& gameMode,
            proofps_dd::Config& config,
            pge_network::PgePacket& pkt, proofps_dd::Player& player,
            const unsigned int nTickrate,
            const unsigned int nClUpdateRate,
            const unsigned int nPhysicsRateMin,
            proofps_dd::WeaponHandling& wpnHandling);

        PlayerAppActionRequest clientKeyboardWhenDisconnectedFromServer();

        bool clientMouseWhenConnectedToServer_mouseMovesXHair(PureObject3D& objXHair);
        bool clientMouseWhenConnectedToServer_Spectating(
            proofps_dd::GameMode& gameMode,
            const proofps_dd::Player& player,
            PureObject3D& objXHair);
        bool clientMouseWhenConnectedToServer(
            proofps_dd::GameMode& gameMode,
            pge_network::PgePacket& pkt,
            proofps_dd::Player& player,
            PureObject3D& objXHair,
            const proofps_dd::InputHandling::PlayerAppActionRequest& playerActionReq);

        void clientUpdatePlayerAsPerInputAndSendUserCmdMoveToServer(
            pge_network::PgePacket& pkt,
            proofps_dd::Player& player,
            PureObject3D& objXHair,
            proofps_dd::GameMode& gameMode);

        void clientMouseWheel(
            const short int& nMouseWheelChange,
            pge_network::PgePacket& pkt,
            proofps_dd::Player& player);

        void regTestDumpToFile(
            proofps_dd::GameMode& gameMode,
            proofps_dd::Player& player,
            const unsigned int nTickrate,
            const unsigned int nClUpdateRate,
            const unsigned int nPhysicsRateMin);  // TODO: could be const if m_mapPlayers wouldnt be used with [] operator ...

    }; // class InputHandling

} // namespace proofps_dd
