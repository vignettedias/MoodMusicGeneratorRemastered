#include "model.hpp"
#include "predictor.hpp"
#include "utils.hpp"

#include <httplib.h>

#include <filesystem>
#include <memory>
#include <string>

namespace moodmusic::api {

void registerRoutes(httplib::Server& server, MoodPredictor& predictor);

int runServer(const std::string& model_path, const std::string& host, int port) {
  auto model = std::make_shared<MoodMusicModel>();

  if (!model->loadModel(model_path)) {
    logWarning("Model could not be loaded from disk, continuing with defaults.");
    model->saveModel(model_path);
  }

  MoodPredictor predictor(model);
  httplib::Server server;

  registerRoutes(server, predictor);

  if (std::filesystem::exists("frontend/index.html")) {
    const bool mounted = server.set_mount_point("/", "frontend");
    if (mounted) {
      logInfo("Frontend mounted at '/'.");
    } else {
      logWarning("Unable to mount frontend directory. API endpoints are still available.");
    }
  } else {
    logWarning("frontend/index.html not found. Static UI will not be served.");
  }

  server.set_error_handler([](const httplib::Request&, httplib::Response& response) {
    if (response.status == 404) {
      response.set_content(
          "{\"error\":\"Route not found. Try POST /predict or open / for the UI.\"}",
          "application/json");
    }
  });

  logInfo("Starting server at http://" + host + ":" + std::to_string(port));
  const bool listening = server.listen(host.c_str(), port);

  if (!listening) {
    logError("Server failed to bind to " + host + ":" + std::to_string(port));
    return 1;
  }

  return 0;
}

}  // namespace moodmusic::api

