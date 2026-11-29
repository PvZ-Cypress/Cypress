#include "pch.h"

#ifdef CYPRESS_GW2

#include <GameModules/GW2Module.h>
#include <GameHooks/fbMainHooks.h>
#include <GameHooks/fbEnginePeerHooks.h>
#include <GameHooks/fbServerHooks.h>
#include <GameHooks/fbClientHooks.h>
#include <Cypress/Core/Server.h>
#include <Cypress/Core/Program.h>
#include <Cypress/Core/Console/ConsoleFunctions.h>

#include "Anticheat/ClientLevelLoadingProtection.h"
#include "Anticheat/PlayerSpawnListener.h"
#include "Anticheat/ServerEventSyncListener.h"
#include "Anticheat/ServerSettingEntityListener.h"
#include "Anticheat/StreamManagerMessageHook.h"

void Cypress::GW2Module::InitGameHooks()
{
	// main hooks
	INIT_HOOK(fb_realMain, OFFSET_FB_REALMAIN);
	INIT_HOOK(fb_main_createWindow, OFFSET_FB_MAIN_CREATEWINDOW);
	INIT_HOOK(fb_Environment_getHostIdentifier, OFFSET_ENVIRONMENT_GETHOSTIDENTIFIER);
	INIT_HOOK(fb_Console_writeConsole, OFFSET_CONSOLE__WRITECONSOLE);
	INIT_HOOK(fb_isInteractionAllowed, OFFSET_FB_ISINTERACTIONALLOWED);
	INIT_HOOK(fb_tickersAllowedToShow, OFFSET_FB_TICKERSALLOWEDTOSHOW);

	// fb::EnginePeer hooks
	INIT_HOOK(fb_EnginePeer_init, OFFSET_FB_ENGINEPEER_INIT);

#if(HAS_DEDICATED_SERVER)
	// fb::Server hooks
	INIT_HOOK(fb_Server_start, OFFSET_FB_SERVER_START);
	INIT_HOOK(fb_Server_update, OFFSET_FB_SERVER_UPDATE);
	INIT_HOOK(fb_editBoxWndProcProxy, OFFSET_EDITBOXWNDPROCPROXY);
	INIT_HOOK(fb_windowProcedure, OFFSET_WINDOWPROCEDURE);
	INIT_HOOK(fb_ServerPVZLevelControlEntity_loadLevel, OFFSET_FB_SERVERPVZLEVELCONTROLENTITY_LOADLEVEL);
	INIT_HOOK(fb_ServerLoadLevelMessage_post, OFFSET_FB_SERVERLOADLEVELMESSAGE_POST);
	INIT_HOOK(fb_ServerConnection_onCreatePlayerMsg, OFFSET_SERVERCONNECTION__ONCREATEPLAYERMESSAGE);
	INIT_HOOK(fb_ServerPlayerManager_addPlayer, OFFSET_SERVERPLAYERMANAGER_ADDPLAYER);
	INIT_HOOK(fb_ServerPlayer_disconnect, OFFSET_SERVERPLAYER_DISCONNECT);
	INIT_HOOK(fb_OnlineManager_connectToAddress, OFFSET_FB_ONLINEMANAGER_CONNECTTOADDRESS);

	// anticheat hooks
	INIT_HOOK(fb_PVZSpawnManager_spawnOnSpawnPoint, 0x140ED2D70);
	INIT_HOOK(fb_ServerEventSyncEntity_Listener_onMessage, 0x1405F12C0);
	INIT_HOOK(fb_network_StreamManagerMessage_addMessagePart, 0x140707A90);
	INIT_HOOK(fb_PVZServerLevelManager_onMessage, 0x140FB49F0);
	INIT_HOOK(fb_ServerSettingEntity_onMessage, 0x14067A300);

#endif

	// fb::Client hooks
	INIT_HOOK(fb_Client_enterState, OFFSET_FB_CLIENT_ENTERSTATE);
	// no idea what this is, it creates some kind of persistence related class
	INIT_HOOK(fb_140DA9B90, OFFSET_FB_140DA9B90);
	INIT_HOOK(fb_OnlineManager_onGotDisconnected, OFFSET_FB_ONLINEMANAGER_ONGOTDISCONNECTED);
}

void Cypress::GW2Module::InitMemPatches()
{
	MemSet(0x1401328DA, 0xE6, 1); //allowCommandlineSettings true
	MemSet(0x1422DC782, 0x00, 1); //change player name format str from %s_%u to %s

	//infinite consumables
	BYTE gw2infconsumables[] = { 0xBA, 0x41, 0x00, 0x00, 0x00, 0x90 };
	MemPatch(0x140D8EF3E, (unsigned char*)gw2infconsumables, sizeof(gw2infconsumables));

	// allowing self revive & team retry without needing to have a corresponding consumable
	// However, these patches alone are not enough to enable self revive/team retry
	// for players on a Cypress private server. The UI controls that govern the in-game
	// self revive and team retry buttons, 'MandownScreen_GardenOps' and 'TeamWipe_GardenOps',
	// read the corresponding consumable inventory count from ClientPlayerPersistenceChannel,
	// a data source which is independent of the functions these patches alter, and display
	// it on screen. Cypress has never interacted with this data source so far (I guess
	// implementing a complete local save system would be required for this), so the game
	// always shows your inventory count as 0. Without a mod, an inventory count of 0
	// means these buttons are never displayed. The code below cannot do anything about this issue.

	// skip inventory check in function DeathListener.SelfRevive
	const BYTE gw2selfreviveinvcheck[] = { 0x0F, 0x84, 0x47, 0x04, 0x00, 0x00 };
	if ( memcmp( (const void*)0x140D96C37, gw2selfreviveinvcheck, sizeof( gw2selfreviveinvcheck ) ) == 0 )
		MemSet( 0x140D96C37, 0x90, sizeof( gw2selfreviveinvcheck ) );
	else
		CYPRESS_LOGMESSAGE( LogLevel::Warning, "self revive patch site mismatch, expected 0F 84 47 04 00 00" );

	// prevent client from emitting 'TeamLifeCounter.OnTeamRevivesExhausted' signal.
	const BYTE gw2teamretrysite[] = { 0x74, 0x21 };
	if ( memcmp( (const void*)0x140F88220, gw2teamretrysite, sizeof( gw2teamretrysite ) ) == 0 )
		MemSet( 0x140F88220, 0x90, sizeof( gw2teamretrysite ) );
	else
		CYPRESS_LOGMESSAGE( LogLevel::Warning, "team retry patch site 1 mismatch, expected 74 21" );

	// the same check exists a second time
	const BYTE gw2teamretrysite2[] = { 0x74, 0x1F };
	if ( memcmp( (const void*)0x140F87A39, gw2teamretrysite2, sizeof( gw2teamretrysite2 ) ) == 0 )
		MemSet( 0x140F87A39, 0x90, sizeof( gw2teamretrysite2 ) );
	else
		CYPRESS_LOGMESSAGE( LogLevel::Warning, "team retry patch site 2 mismatch, expected 74 1F" );

	// stop server side check and consumes a team retry consumable
	const BYTE gw2teamreviveinvcheck[] = { 0x0F, 0x84, 0x9C, 0x04, 0x00, 0x00 };
	if ( memcmp( (const void*)0x140F882F4, gw2teamreviveinvcheck, sizeof( gw2teamreviveinvcheck ) ) == 0 )
		MemSet( 0x140F882F4, 0x90, sizeof( gw2teamreviveinvcheck ) );
	else
		CYPRESS_LOGMESSAGE( LogLevel::Warning, "team retry patch site 3 mismatch, expected 0F 84 9C 04 00 00" );

#if(HAS_DEDICATED_SERVER)
	MemSet(0x1401A9AE0, 0x90, 6); //unlock all commands
#endif
	MemSet(0x140B7C4CC, 0x90, 2); //streaming install skip, perhaps there's a better way than this
}

void Cypress::GW2Module::InitDedicatedServerPatches(Cypress::Server* pServer)
{
	uintptr_t initDedicatedServerPtr = reinterpret_cast<uintptr_t>(&Server::InitDedicatedServer);
	MemPatch(0x1421E21D8, (unsigned char*)&initDedicatedServerPtr, 8);

	//fb::createWindow temp crash fix
	MemSet(0x140139E2E, 0xEB, 1);

	//set server mode in realMain
	BYTE ptch1[] = { 0x01, 0x00 };
	MemPatch(0x14013A5D5, (unsigned char*)ptch1, sizeof(ptch1));

	if (pServer->GetServerLogEnabled())
	{
		MemSet(0x140139B6C, 0x90, 1); //change "Enable Logs" to "Disable Logs"
	}
}

void Cypress::GW2Module::RegisterCommands()
{
	//optional arguments are labeled as opt<argument>
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Server", "RestartLevel", "", Server::ServerRestartLevel);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Server", "LoadLevel", "<levelPath> <inclusionOptions> opt<loadScreenGameMode> opt<loadScreenLevelName> opt<loadScreenLevelDescription> opt<loadScreenUIAssetPath>", Server::ServerLoadLevel);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Server", "KickPlayer", "<playerName> opt<reason>", Server::ServerKickPlayer);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Server", "KickPlayerById", "<playerIndex> opt<reason>", Server::ServerKickPlayerById);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Server", "BanPlayer", "<playerName> opt<reason>", Server::ServerBanPlayer);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Server", "BanPlayerById", "<playerIndex> opt<reason>", Server::ServerBanPlayerById);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Server", "Say", "<message> opt<duration>", Server::ServerSay);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Server", "SayToPlayer", "<message> opt<duration>", Server::ServerSayToPlayer);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Server", "LoadNextPlaylistSetup", "", Server::ServerLoadNextPlaylistSetup);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Server", "UnbanPlayer", "<playerName>", Server::ServerUnbanPlayer);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Server", "AddBan", "<playerName> opt<reason>", Server::ServerAddBan);

	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "Enabled", "<bool>", Anticheat::AnticheatEnabled);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "Verbose", "<bool>", Anticheat::AnticheatVerbose);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "PreventClientBuffs", "<bool>", Anticheat::AnticheatPreventClientBuffs);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "PreventBlacklistedEventSyncs", "<bool>", Anticheat::AnticheatPreventBlacklistedEventSyncs);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "PreventInvalidLoadouts", "<bool>", Anticheat::AnticheatPreventInvalidLoadouts);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "PreventPlayerSwap", "<bool>", Anticheat::AnticheatPreventPlayerSwap);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "PreventAliveWeaponChange", "<bool>", Anticheat::AnticheatPreventAliveWeaponChange);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "PreventSelfRevive", "<bool>", Anticheat::AnticheatPreventSelfRevive);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "PreventServerCrash", "<bool>", Anticheat::AnticheatPreventServerCrash);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "PreventClientLevelLoading", "<bool>", Anticheat::AnticheatPreventClientLevelLoading);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "PreventSyncSettingsFromClients", "<bool>", Anticheat::AnticheatPreventSyncSettingsFromClients);

	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "PrintBlacklistedKits", "", Anticheat::AnticheatPrintBlacklistedKits);

	//used to manually add or remove kits to the blacklist without needing to restart the server, must call Anticheat.ReloadWeaponSets after
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "AddKitToBlacklist", "", Anticheat::AnticheatAddKitToBlacklist);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "RemoveKitFromBlacklist", "", Anticheat::AnticheatRemoveKitFromBlacklist);
	CYPRESS_REGISTER_CONSOLE_FUNCTION("Anticheat", "ReloadWeaponSets", "", Anticheat::AnticheatReloadWeaponSets);
}

#endif
