#include "model.hpp"
#include "predictor.hpp"
#include "utils.hpp"

#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <memory>
#include <thread>

namespace moodmusic::api {
void registerRoutes(httplib::Server& server, MoodPredictor& predictor);
}

TEST(PredictorLogic, DetectsHappyMood) {
  auto model = std::make_shared<moodmusic::MoodMusicModel>();
  moodmusic::MoodPredictor predictor(model);

  const auto result = predictor.predict("I feel joyful and excited about today!", moodmusic::PlaybackMode::Adaptive);

  EXPECT_EQ(result.mood, moodmusic::Mood::Happy);
  EXPECT_FALSE(result.songs.empty());
  EXPECT_GE(result.confidence, 0.5);
}

TEST(PredictorLogic, DetectsCalmMood) {
  auto model = std::make_shared<moodmusic::MoodMusicModel>();
  moodmusic::MoodPredictor predictor(model);

  const auto result = predictor.predict("I need something calm and peaceful for breathing.", moodmusic::PlaybackMode::Studio);

  EXPECT_EQ(result.mood, moodmusic::Mood::Calm);
  EXPECT_EQ(result.arrangement.mode, moodmusic::PlaybackMode::Studio);
  EXPECT_GT(result.arrangement.tempo_bpm, 0);
  EXPECT_FALSE(result.arrangement.events.empty());
}

TEST(ApiContract, PredictEndpointReturnsMoodAndSongs) {
  auto model = std::make_shared<moodmusic::MoodMusicModel>();
  moodmusic::MoodPredictor predictor(model);

  httplib::Server server;
  moodmusic::api::registerRoutes(server, predictor);

  const int port = server.bind_to_any_port("127.0.0.1");
  ASSERT_GT(port, 0);

  std::thread server_thread([&server]() {
    server.listen_after_bind();
  });

  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  httplib::Client client("127.0.0.1", port);
  const nlohmann::json request = {
      {"text", "I feel happy and full of energy"},
      {"mode", "live"},
  };

  const auto response = client.Post("/predict", request.dump(), "application/json");

  ASSERT_TRUE(response);
  EXPECT_EQ(response->status, 200);

  const auto payload = nlohmann::json::parse(response->body);
  EXPECT_TRUE(payload.contains("mood"));
  EXPECT_TRUE(payload.contains("songs"));
  EXPECT_TRUE(payload["songs"].is_array());
  EXPECT_TRUE(payload.contains("arrangement"));
  EXPECT_EQ(payload["mode"], "live");

  server.stop();
  server_thread.join();
}

