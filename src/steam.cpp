#include "./steam.h"

#include <steam/steam_api.h>

#include <cstdint>
#include <iostream>
#include <limits>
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

bool isCloudAvailable() {
  return isAvailable() && SteamRemoteStorage()->IsCloudEnabledForAccount() && SteamRemoteStorage()->IsCloudEnabledForApp();
}

bool writeCloudSave(std::string file, std::string data) {
  if (!isCloudAvailable()) {
    return false;
  }
  return SteamRemoteStorage() -> FileWrite(file.c_str(), data.data(), static_cast<int32>(data.size()));
}

std::optional<std::string> readCloudSave(std::string file) {
  if (!isCloudAvailable() || !SteamRemoteStorage() -> FileExists(file.c_str())) {
    return std::nullopt;
  }
  auto size = SteamRemoteStorage()->GetFileSize(file.c_str());
  if (size < 0) {
    return std::nullopt;
  }
  std::string data(size, '\0');
  auto bytesRead = SteamRemoteStorage()->FileRead(file.c_str(), data.data(), size);
  if (bytesRead != size) {
    return std::nullopt;
  }
  return data;
}
bool deleteCloudSave(std::string file) {
  if (!isCloudAvailable()) {
    return false;
  }
  return SteamRemoteStorage()->FileDelete(file.c_str());
}

bool cloudSaveExists(std::string file) {
  return isCloudAvailable() && SteamRemoteStorage()->FileExists(file.c_str());
}

std::vector<CloudSaveFile> listCloudSaves() {
  std::vector<CloudSaveFile> files;
  if (!isCloudAvailable()) {
    return files;
  }

  auto fileCount = SteamRemoteStorage()->GetFileCount();
  for (int i = 0; i < fileCount; i++) {
    std::int32_t size = 0;
    const char* name = SteamRemoteStorage()->GetFileNameAndSize(i, &size);
    if (name != nullptr) {
      files.push_back(CloudSaveFile{name, size});
    }
  }

  return files;
}



}
