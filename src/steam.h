#pragma once

#include <cstdint>
#include <optional>
#include <string>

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
}
