//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include "predict_engine.h"

#include <rime/composition.h>
#include <rime/config.h>
#include <rime/context.h>
#include <rime/deployer.h>
#include <rime/resource.h>
#include <rime/schema.h>
#include <rime/segmentation.h>
#include <rime/service.h>
#include <rime/ticket.h>

namespace rime {
namespace maoshan {

PredictEngine::PredictEngine(an<PredictDb> db,
                             int max_candidates,
                             int max_iterations)
    : db_(std::move(db)),
      max_candidates_(max_candidates),
      max_iterations_(max_iterations) {}

PredictEngine::~PredictEngine() {
  if (db_) {
    db_->Flush();
  }
}

bool PredictEngine::Predict(Context* ctx, const string& context_query) {
  if (auto* candidates = db_->Lookup(context_query)) {
    query_ = context_query;
    candidates_ = candidates;
    return true;
  }
  Clear();
  return false;
}

void PredictEngine::Learn(const string& context, const string& word) {
  if (db_) {
    db_->Learn(context, word);
  }
}

void PredictEngine::Clear() {
  query_.clear();
  candidates_ = nullptr;
}

void PredictEngine::CreatePredictSegment(Context* ctx) const {
  int end = static_cast<int>(ctx->input().length());
  Segment segment(end, end);
  segment.tags.insert("prediction");
  segment.tags.insert("placeholder");
  ctx->composition().AddSegment(segment);
  ctx->composition().back().tags.erase("raw");
}

PredictEngineComponent::PredictEngineComponent() = default;
PredictEngineComponent::~PredictEngineComponent() = default;

PredictEngine* PredictEngineComponent::Create(const Ticket& ticket) {
  string db_name = "maoshan_pinyin.assoc.txt";
  int max_candidates = 5;
  int max_iterations = 2;
  int max_entries = 64;
  if (auto* schema = ticket.schema) {
    Config* config = schema->config();
    config->GetString("predictor/db", &db_name);
    config->GetInt("predictor/max_candidates", &max_candidates);
    config->GetInt("predictor/max_iterations", &max_iterations);
    config->GetInt("predictor/max_entries", &max_entries);
  }
  the<ResourceResolver> resolver(
      Service::instance().CreateResourceResolver({"predict_db", "", ""}));
  path db_path = resolver->ResolvePath(db_name);
  path user_path =
      Service::instance().deployer().user_data_dir / (db_name + ".user");
  auto db = New<PredictDb>(db_path, user_path, max_entries);
  db->Load();
  return new PredictEngine(db, max_candidates, max_iterations);
}

an<PredictEngine> PredictEngineComponent::GetInstance(const Ticket& ticket) {
  if (Schema* schema = ticket.schema) {
    auto found = instances_.find(schema->schema_id());
    if (found != instances_.end()) {
      if (auto instance = found->second.lock()) {
        return instance;
      }
    }
    an<PredictEngine> new_instance{Create(ticket)};
    if (new_instance) {
      instances_[schema->schema_id()] = new_instance;
      return new_instance;
    }
  }
  return nullptr;
}

}  // namespace maoshan
}  // namespace rime
