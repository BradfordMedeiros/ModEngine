#include "./steam.h"

#include <steam/steam_api.h>

#include <cstdint>
#include <iostream>
#include <memory>
#include <string>

const bool STEAM_ENABLED = true;
const std::uint32_t STEAM_APP_ID = 0;
bool steamInitialized = false;

namespace modengine::steam {

class SteamCallbacks {
public:
  STEAM_CALLBACK(SteamCallbacks, onSteamShutdown, SteamShutdown_t);

  bool shutdownRequested = false;
};

std::unique_ptr<SteamCallbacks> steamCallbacks;

void SteamCallbacks::onSteamShutdown(SteamShutdown_t*) {
  shutdownRequested = true;
}

bool initialize() {
  if (!STEAM_ENABLED || steamInitialized) {
    return steamInitialized;
  }

  if (STEAM_APP_ID != 0 && SteamAPI_RestartAppIfNecessary(STEAM_APP_ID)) {
    return true;
  }

  if (!SteamAPI_Init()) {
    std::cerr << "INFO: Steamworks initialization failed; Steam features disabled" << std::endl;
    return false;
  }

  steamInitialized = true;
  steamCallbacks = std::make_unique<SteamCallbacks>();
  std::cout << "INFO: Steamworks initialized" << std::endl;
  return true;
}

bool runCallbacks() {
  if (STEAM_ENABLED && steamInitialized) {
    SteamAPI_RunCallbacks();
    return steamCallbacks != nullptr && steamCallbacks->shutdownRequested;
  }

  return false;
}

void shutdown() {
  if (!STEAM_ENABLED || !steamInitialized) {
    return;
  }

  steamCallbacks.reset();
  SteamAPI_Shutdown();
  steamInitialized = false;
}

bool isAvailable() {
  return STEAM_ENABLED && steamInitialized;
}

std::optional<UserInfo> getUserInfo() {
  if (!isAvailable()) {
    return std::nullopt;
  }

  UserInfo userInfo;
  const char* personaName = SteamFriends()->GetPersonaName();
  if (personaName != nullptr) {
    userInfo.username = personaName;
  }
  userInfo.steamId = SteamUser()->GetSteamID().ConvertToUint64();
  return userInfo;
}

bool setRichPresence(std::optional<Presence> presence){
  if (!isAvailable()) {
    return false;
  }

  if (!presence.has_value()){
    SteamFriends() -> ClearRichPresence();
    return true;
  }else{
    return SteamFriends() -> SetRichPresence(presence.value().key.c_str(), presence.value().value.c_str());
  }
}

bool unlockAchievement(std::string achievement) {
  if (!isAvailable() || achievement.empty()) {
    return false;
  }

  return SteamUserStats()->SetAchievement(achievement.c_str()) && SteamUserStats()->StoreStats();
}

bool lockAchievement(std::string achievement) {
  if (!isAvailable() || achievement.empty()) {
    return false;
  }

  return SteamUserStats()->ClearAchievement(achievement.c_str()) && SteamUserStats()->StoreStats();
}

bool showAchievements(){
  if (!isAvailable()) {
    return false;
  }

  SteamFriends()->ActivateGameOverlay("Achievements");
  return true;
}

}
