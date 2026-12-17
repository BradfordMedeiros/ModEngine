#include "./steam.h"

#include <steam/steam_api.h>

#include <cstdint>
#include <functional>
#include <iostream>
#include <list>
#include <limits>
#include <memory>
#include <string>
#include <utility>

const bool STEAM_ENABLED = true;
const std::uint32_t STEAM_APP_ID = 0;
bool steamInitialized = false;

namespace modengine::steam {

class SteamCallbacks;

struct LeaderboardFindRequest {
  SteamCallbacks* owner = nullptr;
  std::function<void(bool, std::uint64_t)> callback;
  CCallResult<LeaderboardFindRequest, LeaderboardFindResult_t> result;

  void onResult(LeaderboardFindResult_t* result, bool ioFailure);
};

struct LeaderboardScoreRequest {
  SteamCallbacks* owner = nullptr;
  std::function<void(bool, std::int32_t, std::int32_t)> callback;
  CCallResult<LeaderboardScoreRequest, LeaderboardScoreUploaded_t> result;

  void onResult(LeaderboardScoreUploaded_t* result, bool ioFailure);
};

struct LeaderboardScoresRequest {
  SteamCallbacks* owner = nullptr;
  std::function<void(bool, std::vector<LeaderboardScore>)> callback;
  CCallResult<LeaderboardScoresRequest, LeaderboardScoresDownloaded_t> result;

  void onResult(LeaderboardScoresDownloaded_t* result, bool ioFailure);
};

class SteamCallbacks {
public:
  STEAM_CALLBACK(SteamCallbacks, onSteamShutdown, SteamShutdown_t);

  bool shutdownRequested = false;
  std::list<std::unique_ptr<LeaderboardFindRequest>> leaderboardFindRequests;
  std::list<std::unique_ptr<LeaderboardScoreRequest>> leaderboardScoreRequests;
  std::list<std::unique_ptr<LeaderboardScoresRequest>> leaderboardScoresRequests;
};

std::unique_ptr<SteamCallbacks> steamCallbacks;
std::optional<LeaderboardInfo> leaderboardGetInfo(std::uint64_t leaderboard);

void SteamCallbacks::onSteamShutdown(SteamShutdown_t*) {
  shutdownRequested = true;
}

void LeaderboardFindRequest::onResult(
  LeaderboardFindResult_t* result,
  bool ioFailure
) {
  auto callback = std::move(this->callback);
  if (callback) {
    callback(
      !ioFailure && result->m_bLeaderboardFound,
      static_cast<std::uint64_t>(result->m_hSteamLeaderboard)
    );
  }

  owner->leaderboardFindRequests.remove_if(
    [this](const std::unique_ptr<LeaderboardFindRequest>& request) {
      return request.get() == this;
    }
  );
}

void LeaderboardScoreRequest::onResult(
  LeaderboardScoreUploaded_t* result,
  bool ioFailure
) {
  auto callback = std::move(this->callback);
  if (callback) {
    callback(
      !ioFailure && result->m_bSuccess,
      result->m_nGlobalRankNew,
      result->m_nGlobalRankPrevious
    );
  }

  owner->leaderboardScoreRequests.remove_if(
    [this](const std::unique_ptr<LeaderboardScoreRequest>& request) {
      return request.get() == this;
    }
  );
}

void LeaderboardScoresRequest::onResult(
  LeaderboardScoresDownloaded_t* result,
  bool ioFailure
) {
  auto callback = std::move(this->callback);
  if (!callback) {
    owner->leaderboardScoresRequests.remove_if(
      [this](const std::unique_ptr<LeaderboardScoresRequest>& request) {
        return request.get() == this;
      }
    );
    return;
  }
  if (ioFailure) {
    callback(false, {});
    owner->leaderboardScoresRequests.remove_if(
      [this](const std::unique_ptr<LeaderboardScoresRequest>& request) {
        return request.get() == this;
      }
    );
    return;
  }

  std::vector<LeaderboardScore> scores;
  for (int i = 0; i < result->m_cEntryCount; i++) {
    LeaderboardEntry_t entry;
    std::int32_t details[k_cLeaderboardDetailsMax];
    if (!SteamUserStats()->GetDownloadedLeaderboardEntry(
      result->m_hSteamLeaderboardEntries,
      i,
      &entry,
      details,
      k_cLeaderboardDetailsMax
    )) {
      callback(false, {});
      owner->leaderboardScoresRequests.remove_if(
        [this](const std::unique_ptr<LeaderboardScoresRequest>& request) {
          return request.get() == this;
        }
      );
      return;
    }

    const auto steamId = entry.m_steamIDUser.ConvertToUint64();
    SteamFriends()->RequestUserInformation(entry.m_steamIDUser, true);
    const char* username = SteamFriends()->GetFriendPersonaName(entry.m_steamIDUser);
    scores.push_back(LeaderboardScore{
      .steamId = steamId,
      .username = username == nullptr ? "" : username,
      .rank = entry.m_nGlobalRank,
      .score = entry.m_nScore,
    });
  }

  callback(true, std::move(scores));
  owner->leaderboardScoresRequests.remove_if(
    [this](const std::unique_ptr<LeaderboardScoresRequest>& request) {
      return request.get() == this;
    }
  );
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

///////////////// rich presence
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

///////////////// achievements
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

///////////////// cloud saves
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

///////////////// leaderboards
bool showLeaderboards() {
  if (!isAvailable()) {
    return false;
  }
  const auto appId = SteamUtils()->GetAppID();
  if (appId == 0) {
    return false;
  }
  const auto url = "https://steamcommunity.com/stats/" + std::to_string(appId) + "/leaderboards/";
  SteamFriends()->ActivateGameOverlayToWebPage(url.c_str());
  return true;
}

bool leaderboardFind(std::string name, std::function<void(bool, std::uint64_t)> callback) {
  if (!isAvailable() || name.empty() || !callback || steamCallbacks == nullptr) {
    return false;
  }

  auto call = SteamUserStats()->FindLeaderboard(name.c_str());
  if (call == k_uAPICallInvalid) {
    return false;
  }

  auto request = std::make_unique<LeaderboardFindRequest>();
  request->owner = steamCallbacks.get();
  request->callback = std::move(callback);
  request->result.Set(
    call,
    request.get(),
    &LeaderboardFindRequest::onResult
  );
  steamCallbacks->leaderboardFindRequests.push_back(std::move(request));
  return true;
}

bool leaderboardCreateNumeric(std::string name, std::function<void(bool, std::uint64_t)> callback) {
  if (!isAvailable() || name.empty() || !callback || steamCallbacks == nullptr) {
    return false;
  }

  auto call = SteamUserStats()->FindOrCreateLeaderboard(
    name.c_str(),
    k_ELeaderboardSortMethodDescending,
    k_ELeaderboardDisplayTypeNumeric
  );
  if (call == k_uAPICallInvalid) {
    return false;
  }

  auto request = std::make_unique<LeaderboardFindRequest>();
  request->owner = steamCallbacks.get();
  request->callback = std::move(callback);
  request->result.Set(call, request.get(), &LeaderboardFindRequest::onResult);
  steamCallbacks->leaderboardFindRequests.push_back(std::move(request));
  return true;
}

bool leaderboardSubmitNumericScore(std::uint64_t leaderboard, std::int32_t score, std::function<void(bool, std::int32_t, std::int32_t)> callback) {
  if (!isAvailable() || leaderboard == 0 || !callback || steamCallbacks == nullptr) {
    return false;
  }

  auto call = SteamUserStats()->UploadLeaderboardScore(
    static_cast<SteamLeaderboard_t>(leaderboard),
    k_ELeaderboardUploadScoreMethodKeepBest,
    score,
    nullptr,
    0
  );
  if (call == k_uAPICallInvalid) {
    return false;
  }

  auto request = std::make_unique<LeaderboardScoreRequest>();
  request->owner = steamCallbacks.get();
  request->callback = std::move(callback);
  request->result.Set(
    call,
    request.get(),
    &LeaderboardScoreRequest::onResult
  );
  steamCallbacks->leaderboardScoreRequests.push_back(std::move(request));
  return true;
}

static bool leaderboardDownloadScores(
  std::uint64_t leaderboard,
  std::int32_t start,
  std::int32_t end,
  std::function<void(bool, std::vector<LeaderboardScore>)> callback
) {
  if (
    !isAvailable() ||
    leaderboard == 0 ||
    start < 1 ||
    end < start ||
    !callback ||
    steamCallbacks == nullptr
  ) {
    return false;
  }

  auto call = SteamUserStats()->DownloadLeaderboardEntries(
    static_cast<SteamLeaderboard_t>(leaderboard),
    k_ELeaderboardDataRequestGlobal,
    start,
    end
  );
  if (call == k_uAPICallInvalid) {
    return false;
  }

  auto request = std::make_unique<LeaderboardScoresRequest>();
  request->owner = steamCallbacks.get();
  request->callback = std::move(callback);
  request->result.Set(
    call,
    request.get(),
    &LeaderboardScoresRequest::onResult
  );
  steamCallbacks->leaderboardScoresRequests.push_back(std::move(request));
  return true;
}

void leaderboardRefreshScoreUsernames(
  std::vector<LeaderboardScore>& scores
) {
  if (!isAvailable()) {
    return;
  }

  for (auto& score : scores) {
    CSteamID steamId(static_cast<uint64>(score.steamId));
    SteamFriends()->RequestUserInformation(steamId, true);
    const char* username = SteamFriends()->GetFriendPersonaName(steamId);
    if (username != nullptr && username[0] != '\0') {
      score.username = username;
    }
  }
}

bool leaderboardLoadScores(
  std::string name,
  std::int32_t start,
  std::int32_t end,
  std::function<void(bool, LeaderboardData)> callback
) {
  if (!callback) {
    return false;
  }

  return leaderboardFind(
    std::move(name),
    [start, end, callback = std::move(callback)](
      bool found,
      std::uint64_t leaderboard
    ) mutable {
      if (!found) {
        callback(false, {});
        return;
      }

      auto info = leaderboardGetInfo(leaderboard);
      if (!info.has_value()) {
        callback(false, {});
        return;
      }

      if (!leaderboardDownloadScores(
        leaderboard,
        start,
        end,
        [info = std::move(info), callback, leaderboard](
          bool loaded,
          std::vector<LeaderboardScore> scores
        ) mutable {
          if (!loaded) {
            callback(false, {});
            return;
          }

          callback(true, LeaderboardData{
            .handle = leaderboard,
            .info = std::move(info.value()),
            .scores = std::move(scores),
          });
        }
      )) {
        callback(false, {});
      }
    }
  );
}

std::optional<LeaderboardInfo> leaderboardGetInfo(std::uint64_t leaderboard) {
  if (!isAvailable() || leaderboard == 0) {
    return std::nullopt;
  }

  auto steamLeaderboard = static_cast<SteamLeaderboard_t>(leaderboard);
  const char* name = SteamUserStats()->GetLeaderboardName(steamLeaderboard);
  if (name == nullptr) {
    return std::nullopt;
  }

  auto displayType = SteamUserStats()->GetLeaderboardDisplayType(steamLeaderboard);
  std::string displayTypeName;
  switch (displayType) {
    case k_ELeaderboardDisplayTypeNumeric:
      displayTypeName = "numeric";
      break;
    case k_ELeaderboardDisplayTypeTimeSeconds:
      displayTypeName = "time_seconds";
      break;
    case k_ELeaderboardDisplayTypeTimeMilliSeconds:
      displayTypeName = "time_milliseconds";
      break;
    default:
      displayTypeName = "unknown";
      break;
  }

  return LeaderboardInfo{
    .name = name,
    .entryCount = SteamUserStats()->GetLeaderboardEntryCount(steamLeaderboard),
    .ascending = SteamUserStats()->GetLeaderboardSortMethod(steamLeaderboard) == k_ELeaderboardSortMethodAscending,
    .displayType = displayTypeName,
  };
}



}
