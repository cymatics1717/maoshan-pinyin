//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include "maoshan_editor.h"

#include <rime/composition.h>
#include <rime/context.h>
#include <rime/engine.h>
#include <rime/key_event.h>
#include <rime/key_table.h>

namespace rime {
namespace maoshan {

MaoshanEditor::MaoshanEditor(const Ticket& ticket) : Processor(ticket) {}

ProcessResult MaoshanEditor::ProcessKeyEvent(const KeyEvent& key_event) {
  if (key_event.release() || key_event.ctrl() || key_event.alt() ||
      key_event.super()) {
    return kNoop;
  }
  Context* ctx = engine_->context();
  int keycode = key_event.keycode();
  if (keycode == XK_Escape) {
    // Microsoft Pinyin deletes the whole composition on Esc.
    if (!ctx->IsComposing()) {
      return kNoop;
    }
    ctx->Clear();
    return kAccepted;
  }
  if (keycode != XK_Return) {
    return kNoop;
  }
  if (ctx->input().empty() || !ctx->HasMenu()) {
    // Nothing to close; let express_editor commit the raw input.
    return kNoop;
  }
  // Close the candidate window but keep the pinyin editable. Typing another
  // key rebuilds the menu; pressing Enter again commits the raw input.
  ctx->composition().back().menu.reset();
  return kAccepted;
}

MaoshanEditor* MaoshanEditorComponent::Create(const Ticket& ticket) {
  return new MaoshanEditor(ticket);
}

}  // namespace maoshan
}  // namespace rime
