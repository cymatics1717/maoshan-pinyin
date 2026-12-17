//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include "predictor.h"

#include <rime/composition.h>
#include <rime/context.h>
#include <rime/engine.h>
#include <rime/key_event.h>
#include <rime/key_table.h>

namespace rime {
namespace maoshan {

namespace {
bool IsSkippableCommitType(const string& type) {
  return type == "punct" || type == "raw" || type == "thru";
}
}  // namespace

Predictor::Predictor(const Ticket& ticket, an<PredictEngine> engine)
    : Processor(ticket), predict_engine_(std::move(engine)) {
  Context* context = engine_->context();
  select_connection_ = context->select_notifier().connect(
      [this](Context* ctx) { OnSelect(ctx); });
  update_connection_ = context->update_notifier().connect(
      [this](Context* ctx) { OnContextUpdate(ctx); });
}

Predictor::~Predictor() {
  select_connection_.disconnect();
  update_connection_.disconnect();
}

ProcessResult Predictor::ProcessKeyEvent(const KeyEvent& key_event) {
  if (!predict_engine_) {
    return kNoop;
  }
  int keycode = key_event.keycode();
  Context* ctx = engine_->context();
  bool prediction_active = !ctx->composition().empty() &&
                           ctx->composition().back().HasTag("prediction");
  // Like Microsoft Pinyin: space selects the highlighted suggestion (handled
  // by express_editor), Enter closes the suggestion window without selecting.
  if (keycode == XK_BackSpace || keycode == XK_Escape || keycode == XK_Return) {
    last_action_ = kDelete;
    predict_engine_->Clear();
    iteration_counter_ = 0;
    if (prediction_active) {
      ctx->Clear();
      return kAccepted;
    }
  } else {
    last_action_ = kUnspecified;
  }
  return kNoop;
}

void Predictor::OnSelect(Context* /*ctx*/) {
  last_action_ = kSelect;
}

void Predictor::OnContextUpdate(Context* ctx) {
  if (self_updating_ || !predict_engine_ || !ctx ||
      !ctx->composition().empty() || !ctx->get_option("prediction") ||
      last_action_ == kDelete) {
    return;
  }
  const auto& history = ctx->commit_history();
  if (history.empty()) {
    return;
  }
  const CommitRecord& last_commit = history.back();
  if (IsSkippableCommitType(last_commit.type)) {
    predict_engine_->Clear();
    iteration_counter_ = 0;
    return;
  }
  if (last_commit.type == "prediction") {
    int max_iterations = predict_engine_->max_iterations();
    ++iteration_counter_;
    if (max_iterations > 0 && iteration_counter_ >= max_iterations) {
      predict_engine_->Clear();
      iteration_counter_ = 0;
      if (!ctx->composition().empty() &&
          ctx->composition().back().HasTag("prediction")) {
        ctx->Clear();
      }
      return;
    }
  } else {
    // A normal commit starts a new chained-prediction run.
    iteration_counter_ = 0;
  }
  // Learn the transition between consecutive committed segments.
  if (last_commit.text != last_commit_text_) {
    if (!previous_commit_text_.empty()) {
      predict_engine_->Learn(previous_commit_text_, last_commit.text);
    }
    previous_commit_text_ = last_commit.text;
    last_commit_text_ = last_commit.text;
  }
  PredictAndUpdate(ctx, last_commit.text);
}

void Predictor::PredictAndUpdate(Context* ctx, const string& context_query) {
  if (predict_engine_->Predict(ctx, context_query)) {
    predict_engine_->CreatePredictSegment(ctx);
    self_updating_ = true;
    ctx->update_notifier()(ctx);
    self_updating_ = false;
  }
}

PredictorComponent::PredictorComponent(
    an<PredictEngineComponent> engine_factory)
    : engine_factory_(std::move(engine_factory)) {}

PredictorComponent::~PredictorComponent() = default;

Predictor* PredictorComponent::Create(const Ticket& ticket) {
  return new Predictor(ticket, engine_factory_->GetInstance(ticket));
}

}  // namespace maoshan
}  // namespace rime
