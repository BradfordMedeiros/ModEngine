#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace modengine::steam {
  struct UserInfo {
    std::string username;
    std::uint64_t steamId = 0;
  };

  bool initialize();
  bool runCallbacks();
  void shutdown();
  bool isAvailable();

  // api functions
  std::optional<UserInfo> getUserInfo();

  struct Presence {
    std::string key;
    std::string value;
  };
  bool setRichPresence(std::optional<Presence> presence);
  bool unlockAchievement(std::string achievement);
  bool lockAchievement(std::string achievement);
  bool showAchievements();

  bool isCloudAvailable();
  bool writeCloudSave(std::string file, std::string data);
  std::optional<std::string> readCloudSave(std::string file);
  bool deleteCloudSave(std::string file);
  bool cloudSaveExists(std::string file);
  struct CloudSaveFile {
    std::string name;
    std::int32_t size = 0;
  };
  std::vector<CloudSaveFile> listCloudSaves();

}
