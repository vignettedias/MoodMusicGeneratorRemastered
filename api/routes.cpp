#include "predictor.hpp"
#include "utils.hpp"

#include <httplib.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <string>

namespace moodmusic::api {
namespace {

void applyCorsHeaders(httplib::Response& response) {
  response.set_header("Access-Control-Allow-Origin", "*");
  response.set_header("Access-Control-Allow-Headers", "Content-Type, Authorization");
  response.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  response.set_header("Access-Control-Max-Age", "86400");
}

std::string summarizeTextForLogs(const std::string& text) {
  constexpr std::size_t kMaxLen = 64;
  if (text.size() <= kMaxLen) {
    return text;
  }

  return text.substr(0, kMaxLen) + "...";
}

nlohmann::json predictionToJson(const PredictionResult& result) {
  nlohmann::json payload;
  payload["mood"] = MoodMusicModel::moodToString(result.mood);
  payload["confidence"] = result.confidence;
  payload["mode"] = playbackModeToString(result.playback_mode);

  nlohmann::json songs = nlohmann::json::array();
  nlohmann::json song_details = nlohmann::json::array();

  for (const auto& song : result.songs) {
    songs.push_back(song.title + " - " + song.artist);
    song_details.push_back({
        {"title", song.title},
        {"artist", song.artist},
        {"genre", song.genre},
        {"reason", song.reason},
    });
  }

  payload["songs"] = std::move(songs);
  payload["song_details"] = std::move(song_details);

  payload["arrangement"] = {
      {"tempo_bpm", result.arrangement.tempo_bpm},
      {"scale", result.arrangement.scale},
      {"instrument", result.arrangement.instrument},
      {"mode", playbackModeToString(result.arrangement.mode)},
      {"midi_event_count", result.arrangement.events.size()},
  };

  return payload;
}

}  // namespace

void registerRoutes(httplib::Server& server, MoodPredictor& predictor) {
  server.Options("/predict", [](const httplib::Request&, httplib::Response& response) {
    applyCorsHeaders(response);
    response.status = 204;
  });

  server.Options("/health", [](const httplib::Request&, httplib::Response& response) {
    applyCorsHeaders(response);
    response.status = 204;
  });

  server.Options("/modes", [](const httplib::Request&, httplib::Response& response) {
    applyCorsHeaders(response);
    response.status = 204;
  });

  server.Post("/predict", [&predictor](const httplib::Request& request, httplib::Response& response) {
    try {
      const auto body = nlohmann::json::parse(request.body);

      if (!body.contains("text") || !body["text"].is_string()) {
        logWarning("POST /predict rejected: missing or invalid 'text' field.");
        applyCorsHeaders(response);
        response.status = 400;
        response.set_content(
            R"({"error":"Invalid request body. Expected JSON with a string field named 'text'."})",
            "application/json");
        return;
      }

      const std::string text = trim(body["text"].get<std::string>());
      if (text.empty()) {
        logWarning("POST /predict rejected: empty text payload.");
        applyCorsHeaders(response);
        response.status = 400;
        response.set_content(
            R"({"error":"Field 'text' must not be empty."})",
            "application/json");
        return;
      }

      const PlaybackMode mode = playbackModeFromString(body.value("mode", "adaptive"));
      const bool play_live = body.value("play_live", false);

      logInfo(
          "POST /predict from " + request.remote_addr +
          " | mode=" + playbackModeToString(mode) +
          " | text='" + summarizeTextForLogs(text) + "'");

      PredictionResult result = predictor.predict(text, mode);
      nlohmann::json payload = predictionToJson(result);

      if (play_live) {
        std::string playback_error;
        const bool played = playArrangementWithRtMidi(result.arrangement, playback_error);

        payload["playback"] = {
            {"requested", true},
            {"success", played},
            {"message", played ? "Playback sent to MIDI output port 0." : playback_error},
        };
      } else {
        payload["playback"] = {
            {"requested", false},
            {"success", false},
            {"message", "Live playback skipped."},
        };
      }

      applyCorsHeaders(response);
      response.status = 200;
      response.set_content(payload.dump(2), "application/json");
    } catch (const nlohmann::json::parse_error& ex) {
      logWarning(std::string("POST /predict malformed JSON: ") + ex.what());
      applyCorsHeaders(response);
      response.status = 400;
      response.set_content(
          nlohmann::json({
              {"error", "Malformed JSON payload."},
              {"details", ex.what()},
          })
              .dump(2),
          "application/json");
    } catch (const std::exception& ex) {
      logError(std::string("Unhandled /predict exception: ") + ex.what());
      applyCorsHeaders(response);
      response.status = 500;
      response.set_content(
          nlohmann::json({
              {"error", "Internal server error."},
          })
              .dump(2),
          "application/json");
    }
  });

  server.Get("/health", [](const httplib::Request&, httplib::Response& response) {
    applyCorsHeaders(response);
    response.status = 200;
    response.set_content(
        nlohmann::json({
            {"status", "ok"},
            {"service", "mood-music-generator-cpp"},
        })
            .dump(2),
        "application/json");
  });

  server.Get("/modes", [](const httplib::Request&, httplib::Response& response) {
    applyCorsHeaders(response);
    response.status = 200;
    response.set_content(
        nlohmann::json({
            {"supported_modes", nlohmann::json::array({"studio", "live", "adaptive", "generative"})},
            {"rtmidi_available", rtMidiAvailable()},
            {"notes", "When rtmidi_available=false, mode generation still works but does not stream live MIDI."},
        })
            .dump(2),
        "application/json");
  });
}

}  // namespace moodmusic::api
