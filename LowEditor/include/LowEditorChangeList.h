#pragma once

#include "LowEditorApi.h"

#include "LowUtilHandle.h"
#include "LowUtilContainers.h"
#include "LowUtilDiffUtil.h"

namespace Low {
  namespace Editor {
    struct ChangeList;
    struct Transaction;

    struct Operation
    {
      virtual ~Operation() = default;

      virtual void execute(ChangeList &p_ChangeList,
                           Transaction &p_Transaction) = 0;

      virtual Util::UniquePtr<Operation>
      invert(ChangeList &p_ChangeList,
             Transaction &p_Transaction) = 0;
    };

    // Owns its operations. Move-only.
    struct Transaction
    {
      Transaction(Util::String p_Title);

      Transaction(Transaction &&) noexcept = default;
      Transaction &operator=(Transaction &&) noexcept = default;
      Transaction(const Transaction &) = delete;
      Transaction &operator=(const Transaction &) = delete;

      Transaction &
      add_operation(Util::UniquePtr<Operation> p_Operation);
      Util::List<Util::UniquePtr<Operation>> &get_operations();

      void execute(ChangeList &p_ChangeList);
      Transaction invert(ChangeList &p_ChangeList) const;

      bool empty() const;

      Transaction &add_diff(Util::Handle p_Handle,
                            Util::StoredHandle &p_H1,
                            Util::StoredHandle &p_H2);

      static Transaction from_diff(Util::Handle p_Handle,
                                   Util::StoredHandle &p_H1,
                                   Util::StoredHandle &p_H2);

      Util::String m_Title;

    protected:
      Util::List<Util::UniquePtr<Operation>> m_Operations;
    };

    struct ChangeList
    {
      ChangeList();
      void undo();
      void redo();

      // Flushes any pending gesture first, then pushes the entry.
      void add_entry(Transaction &&p_Transaction);

      // Submit a transaction that may be part of a continuous user
      // interaction (dragging, typing). p_ActiveId is
      // ImGui::GetActiveID() at the time of the call. Submissions
      // made while the same widget stays active are merged into one
      // pending transaction (first old value, newest new value per
      // handle+property), which is pushed as a single entry once the
      // interaction ends. An empty transaction is a no-op.
      void submit(Transaction &&p_Transaction, u32 p_ActiveId);

      // Call once per frame before any widgets are rendered, with
      // ImGui::GetActiveID(). Flushes the pending gesture when its
      // widget is no longer active.
      void begin_frame(u32 p_ActiveId);

      // Pushes the pending gesture (if any) as a normal entry.
      void flush();

      bool has_mapping(Util::Handle p_Handle);
      Util::Handle get_mapping(Util::Handle p_Handle);
      void remove_mapping(Util::Handle p_Handle);
      void set_mapping(Util::Handle p_From, Util::Handle p_To);

      Transaction &peek();
      Transaction pop();

      Util::List<Transaction> m_Changelist;
      // Index of the last applied entry, -1 if nothing is applied.
      // Must stay signed, otherwise undoing the first entry wraps.
      i32 m_ChangePointer;

    protected:
      void push_entry(Transaction &&p_Transaction);
      void merge_into_pending(Transaction &p_Transaction);

      Util::Map<Util::Handle, Util::Handle> m_Mappings;

      // Gesture in progress. Lives outside the undo stack until the
      // interaction ends.
      Transaction m_Pending;
      bool m_HasPending;
      u32 m_PendingGesture;
      // Active widget id when the current frame started. Needed so
      // the change made on the release frame (where ImGui has
      // already cleared the active id) still joins the gesture.
      u32 m_FrameStartGesture;
    };

    struct LOW_EDITOR_API DiffTracker
    {
      DiffTracker(Util::Handle p_Handle);
      ~DiffTracker();

    private:
      Util::Handle m_Handle;
      Util::StoredHandle m_Stored;
    };

  } // namespace Editor
} // namespace Low
