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

// Keys that start real input instead of acting on the suggestion itself.
// Space and the digit keys keep selecting the highlighted suggestion.
bool IsEditingKey(int keycode) {
  return keycode > 0x20 && keycode < 0x7f &&
         (keycode < '0' || keycode > '9');
}
}  // namespace

Predictor::Predictor(const Ticket& ticket, an<PredictEngine> engine)
    : Processor(ticket), predict_engine_(std::move(engine)) {
  Context* context = engine_->context();
  select_connection_ = context->select_notifier().connect(
      [this](Context* ctx) { OnSelect(ctx); });
  update_connection_ = context->update_notifier().connect(
      [this](Context* ctx) { OnContextUpdate(ctx); });
  abort_connection_ = context->abort_notifier().connect(
      [this](Context* ctx) { OnAbort(ctx); });
}

Predictor::~Predictor() {
  select_connection_.disconnect();
  update_connection_.disconnect();
  abort_connection_.disconnect();
}

ProcessResult Predictor::ProcessKeyEvent(const KeyEvent& key_event) {
  if (!predict_engine_ || key_event.release()) {
    return kNoop;
  }
  int keycode = key_event.keycode();
  Context* ctx = engine_->context();
  bool prediction_active = !ctx->composition().empty() &&
                           ctx->composition().back().HasTag("prediction");
  // Like Microsoft Pinyin: space selects the highlighted suggestion (handled
  // by express_editor), Enter commits the raw input or reaches the
  // application, and Backspace/Enter are never swallowed by the suggestion
  // window.
  if (keycode == XK_BackSpace || keycode == XK_Escape || keycode == XK_Return) {
    last_action_ = kDelete;
    iteration_counter_ = 0;
    if (prediction_active) {
      ctx->Clear();
      // Esc only dismisses the suggestion. Backspace and Enter should still
      // do their normal job in the same key press (delete text, send the
      // message), otherwise the first press looks like it was lost.
      return keycode == XK_Escape ? kAccepted : kNoop;
    }
    return kNoop;
  }
  last_action_ = kUnspecified;
  if (prediction_active && IsEditingKey(keycode)) {
    // The suggestion is a zero-length placeholder at the end of the
    // composition. If it lingers, the next key extends it and it keeps the
    // "prediction" tag, so a later Backspace/Enter would clear the whole
    // composition. Drop it before the speller starts a fresh segment.
    auto& composition = ctx->composition();
    if (composition.back().start == composition.back().end) {
      composition.pop_back();
    }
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
    iteration_counter_ = 0;
    return;
  }
  if (last_commit.type == "prediction") {
    int max_iterations = predict_engine_->max_iterations();
    ++iteration_counter_;
    if (max_iterations > 0 && iteration_counter_ >= max_iterations) {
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

void Predictor::OnAbort(Context* ctx) {
  // The frontend aborts the composition when the input is reset or focus
  // moves to another window. Drop the prediction instead of rebuilding it
  // from the commit history, otherwise the suggestion bar follows the user
  // into the next window.
  last_action_ = kDelete;
  iteration_counter_ = 0;
  // The commit history is the cache the prediction and the learning are
  // derived from. Forget it together with the last words seen, or the next
  // window would be predicted from what was typed in the previous one.
  last_commit_text_.clear();
  previous_commit_text_.clear();
  if (!ctx) {
    return;
  }
  ctx->commit_history().clear();
  if (ctx->composition().empty()) {
    return;
  }
  // AbortComposition() clears the context before firing this notifier, but
  // that clear already triggered an update which may have rebuilt the
  // prediction segment. Clear again while prediction is suppressed so the
  // candidate window is really gone.
  self_updating_ = true;
  ctx->Clear();
  self_updating_ = false;
}

void Predictor::PredictAndUpdate(Context* ctx, const string& context_query) {
  const vector<AssocEntry>* candidates =
      predict_engine_->Lookup(context_query);
  if (!candidates || candidates->empty()) {
    return;
  }
  predict_engine_->CreatePredictSegment(ctx);
  self_updating_ = true;
  ctx->update_notifier()(ctx);
  self_updating_ = false;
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
