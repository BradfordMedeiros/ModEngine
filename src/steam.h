#pragma once

#include <cstdint>
#include <functional>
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

  ///////////////// rich presence
  struct Presence {
    std::string key;
    std::string value;
  };
  bool setRichPresence(std::optional<Presence> presence);

  ///////////////// achievements
  bool unlockAchievement(std::string achievement);
  bool lockAchievement(std::string achievement);
  bool showAchievements();

  ///////////////// cloud saves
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

  ///////////////// leaderboards
  bool leaderboardFind(std::string name, std::function<void(bool, std::uint64_t)> callback);
  bool leaderboardCreateNumeric(std::string name, std::function<void(bool, std::uint64_t)> callback);
  bool leaderboardSubmitNumericScore(std::uint64_t leaderboard, std::int32_t score, std::function<void(bool, std::int32_t, std::int32_t)> callback);

  struct LeaderboardInfo {
    std::string name;
    std::int32_t entryCount = 0;
    bool ascending = false;
    std::string displayType;
  };
  struct LeaderboardScore {
    std::uint64_t steamId = 0;
    std::string username;
    std::int32_t rank = 0;
    std::int32_t score = 0;
  };
  void leaderboardRefreshScoreUsernames(std::vector<LeaderboardScore>& scores);

  struct LeaderboardData {
    std::uint64_t handle = 0;
    LeaderboardInfo info;
    std::vector<LeaderboardScore> scores;
  };

  std::optional<LeaderboardInfo> leaderboardGetInfo(std::uint64_t leaderboard);
  bool leaderboardLoadScores(
    std::string name,
    std::int32_t start,
    std::int32_t end,
    std::function<void(bool, LeaderboardData)> callback
  );
  bool showLeaderboards();

}
