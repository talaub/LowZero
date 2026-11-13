#include "LowEditorChangeList.h"
#include "LowEditor.h"

#include "LowEditorCommonOperations.h"

#include "LowUtilLogger.h"

#include "imgui.h"
#include "imgui_internal.h"

#define CHANGELIST_MAX_SIZE 100

namespace Low {
  namespace Editor {
    DiffTracker::DiffTracker(Util::Handle p_Handle)
        : m_Handle(p_Handle)
    {
      Util::DiffUtil::store_handle(m_Stored, p_Handle);
    }

    DiffTracker::~DiffTracker()
    {
      Util::StoredHandle l_NewStored;
      Util::DiffUtil::store_handle(l_NewStored, m_Handle);

      Transaction l_Transaction =
          Transaction::from_diff(m_Handle, m_Stored, l_NewStored);

      // TODO: Make changelist configurable
      Editor::get_global_changelist().submit(std::move(l_Transaction),
                                             ImGui::GetActiveID());
    }

    Transaction::Transaction(Util::String p_Title) : m_Title(p_Title)
    {
    }

    Util::List<Util::UniquePtr<Operation>> &
    Transaction::get_operations()
    {
      return m_Operations;
    }

    bool Transaction::empty() const
    {
      return m_Operations.empty();
    }

    void Transaction::execute(ChangeList &p_ChangeTracker)
    {
      // Executes all of the operations in this transaction one by one
      for (auto it = m_Operations.begin(); it != m_Operations.end();
           ++it) {
        (*it)->execute(p_ChangeTracker, *this);
      }
    }

    Transaction Transaction::invert(ChangeList &p_ChangeTracker) const
    {
      Transaction invertedTransaction("TempInverted");
      for (int i = m_Operations.size() - 1; i >= 0; --i) {
        invertedTransaction.add_operation(m_Operations[i]->invert(
            p_ChangeTracker, invertedTransaction));
      }

      return invertedTransaction;
    }

    Transaction &
    Transaction::add_operation(Util::UniquePtr<Operation> p_Operation)
    {
      // Adds an operation to the current transaction and takes
      // ownership of it
      // Works corresponding to the builder pattern to it returns
      // itself
      m_Operations.push_back(std::move(p_Operation));
      return *this;
    }

    Transaction &Transaction::add_diff(Util::Handle p_Handle,
                                       Util::StoredHandle &p_H1,
                                       Util::StoredHandle &p_H2)
    {
      Util::List<Util::Name> l_ChangedProperties;
      Util::DiffUtil::diff(p_H1, p_H2, l_ChangedProperties);

      Util::List<Util::Name> l_ChangedEditorProperties;

      Util::RTTI::TypeInfo &l_TypeInfo =
          Util::Handle::get_type_info(p_H1.typeId);

      for (auto it = l_ChangedProperties.begin();
           it != l_ChangedProperties.end(); ++it) {
        if (l_TypeInfo.properties[*it].editorProperty) {
          l_ChangedEditorProperties.push_back(*it);
        }
      }

      if (l_ChangedEditorProperties.empty()) {
        return *this;
      }

      for (auto it = l_ChangedEditorProperties.begin();
           it != l_ChangedEditorProperties.end(); ++it) {

        add_operation(Util::make_unique<
                      CommonOperations::PropertyEditOperation>(
            p_Handle, *it, p_H1.properties[*it],
            p_H2.properties[*it]));
      }

      return *this;
    }

    Transaction Transaction::from_diff(Util::Handle p_Handle,
                                       Util::StoredHandle &p_H1,
                                       Util::StoredHandle &p_H2)
    {
      Util::List<Util::Name> l_ChangedProperties;
      Util::DiffUtil::diff(p_H1, p_H2, l_ChangedProperties);

      Util::List<Util::Name> l_ChangedEditorProperties;

      Util::RTTI::TypeInfo &l_TypeInfo =
          Util::Handle::get_type_info(p_H1.typeId);

      for (auto it = l_ChangedProperties.begin();
           it != l_ChangedProperties.end(); ++it) {
        if (l_TypeInfo.properties[*it].editorProperty) {
          l_ChangedEditorProperties.push_back(*it);
        }
      }

      if (l_ChangedEditorProperties.empty()) {
        return Transaction("");
      }

      Util::String l_Title = "Edit ";
      if (l_ChangedEditorProperties.size() == 1) {
        l_Title += l_ChangedEditorProperties[0].c_str();
      } else {
        l_Title += "multiple properties";
      }

      l_Title += " on ";

      l_Title += l_TypeInfo.name.c_str();

      Transaction l_Transaction(l_Title);

      for (auto it = l_ChangedEditorProperties.begin();
           it != l_ChangedEditorProperties.end(); ++it) {

        l_Transaction.add_operation(
            Util::make_unique<
                CommonOperations::PropertyEditOperation>(
                p_Handle, *it, p_H1.properties[*it],
                p_H2.properties[*it]));
      }

      return l_Transaction;
    }

    ChangeList::ChangeList()
        : m_ChangePointer(-1), m_Pending(""), m_HasPending(false),
          m_PendingGesture(0), m_FrameStartGesture(0)
    {
    }

    void ChangeList::add_entry(Transaction &&p_Transaction)
    {
      flush();
      push_entry(std::move(p_Transaction));
    }

    void ChangeList::flush()
    {
      if (!m_HasPending) {
        return;
      }

      m_HasPending = false;
      m_PendingGesture = 0;
      push_entry(std::move(m_Pending));
      m_Pending = Transaction("");
    }

    void ChangeList::begin_frame(u32 p_ActiveId)
    {
      if (m_HasPending && p_ActiveId != m_PendingGesture) {
        flush();
      }
      m_FrameStartGesture = p_ActiveId;
    }

    void ChangeList::merge_into_pending(Transaction &p_Transaction)
    {
      bool l_Appended = false;

      for (auto &i_NewOp : p_Transaction.get_operations()) {
        auto *i_NewEdit =
            dynamic_cast<CommonOperations::PropertyEditOperation *>(
                i_NewOp.get());

        bool i_Merged = false;
        if (i_NewEdit) {
          for (auto &i_PendingOp : m_Pending.get_operations()) {
            auto *i_PendingEdit = dynamic_cast<
                CommonOperations::PropertyEditOperation *>(
                i_PendingOp.get());
            if (i_PendingEdit &&
                i_PendingEdit->m_Handle == i_NewEdit->m_Handle &&
                i_PendingEdit->m_PropertyName ==
                    i_NewEdit->m_PropertyName) {
              // Keep the original old value, take the newest value
              i_PendingEdit->m_NewValue = i_NewEdit->m_NewValue;
              i_Merged = true;
              break;
            }
          }
        }

        if (!i_Merged) {
          m_Pending.add_operation(std::move(i_NewOp));
          l_Appended = true;
        }
      }

      if (l_Appended && m_Pending.get_operations().size() > 1) {
        m_Pending.m_Title = "Edit multiple properties";
      }
    }

    void ChangeList::submit(Transaction &&p_Transaction,
                            u32 p_ActiveId)
    {
      // An empty diff must never touch the pending gesture, other
      // trackers run every frame while one widget is being dragged.
      if (p_Transaction.empty()) {
        return;
      }

      const u32 l_Gesture =
          p_ActiveId != 0 ? p_ActiveId : m_FrameStartGesture;

      if (l_Gesture == 0) {
        add_entry(std::move(p_Transaction));
        return;
      }

      if (m_HasPending && m_PendingGesture == l_Gesture) {
        merge_into_pending(p_Transaction);
        return;
      }

      flush();
      m_Pending = std::move(p_Transaction);
      m_PendingGesture = l_Gesture;
      m_HasPending = true;
    }

    void ChangeList::push_entry(Transaction &&p_Transaction)
    {
      if (p_Transaction.empty()) {
        return;
      }

      // If the current pointer is not at the end of the changelist,
      // that means that we have to delete all the changes that
      // happened since then before pushing the new change.
      // Destroying a Transaction frees its operations.
      while ((i32)m_Changelist.size() - 1 > m_ChangePointer) {
        m_Changelist.pop_back();
      }

      if (m_Changelist.size() >= CHANGELIST_MAX_SIZE) {
        // Drop the oldest entry
        m_Changelist.erase(m_Changelist.begin());
      }

      // Push the new entry to the changelist and adjust the
      // changepointer to now point to the index of the newest entry
      m_Changelist.push_back(std::move(p_Transaction));
      m_ChangePointer = (i32)m_Changelist.size() - 1;
    }

    bool ChangeList::has_mapping(Util::Handle p_Handle)
    {
      return m_Mappings.find(p_Handle) != m_Mappings.end();
    }

    void ChangeList::remove_mapping(Util::Handle p_Handle)
    {
      auto l_Pos = m_Mappings.find(p_Handle);

      if (l_Pos != m_Mappings.end()) {
        m_Mappings.erase(l_Pos);
      }
    }

    void ChangeList::set_mapping(Util::Handle p_From,
                                 Util::Handle p_To)
    {
      if (p_From != p_To) {
        m_Mappings[p_From] = p_To;
      }
    }

    Util::Handle ChangeList::get_mapping(Util::Handle p_Handle)
    {
      Util::Handle l_Handle = p_Handle;
      auto l_Pos = m_Mappings.find(p_Handle);

      while (l_Pos != m_Mappings.end()) {
        l_Handle = l_Pos->second;
        l_Pos = m_Mappings.find(l_Handle);
      }
      return l_Handle;
    }

    Transaction &ChangeList::peek()
    {
      flush();
      return m_Changelist[m_ChangePointer];
    }

    Transaction ChangeList::pop()
    {
      Transaction l_Transaction = std::move(peek());
      m_Changelist.erase(m_Changelist.begin() + m_ChangePointer);
      m_ChangePointer--;
      return l_Transaction;
    }

    void ChangeList::undo()
    {
      flush();
      if (m_ChangePointer < 0) {
        // Undo only works if there is an entry that could be undone
        // So if this happens there are no actions left to undo
        return;
      }
      // Inverts the entry the changepointer currently points to and
      // executes it
      Transaction l_InvertedTransaction =
          m_Changelist[m_ChangePointer].invert(*this);
      l_InvertedTransaction.execute(*this);
      // The inverted transaction is only temporary and frees its
      // operations when it goes out of scope
      // Decrease the changepointer to it points to the previous entry
      m_ChangePointer--;
    }

    void ChangeList::redo()
    {
      flush();
      if (m_ChangePointer >= (i32)m_Changelist.size() - 1) {
        // We are already pointing to the newest entry in the
        // changelist, so there is nothing left to redo
        return;
      }

      // Move the changepointer to the next entry and execute it
      m_ChangePointer++;
      m_Changelist[m_ChangePointer].execute(*this);
    }

  } // namespace Editor
} // namespace Low

#undef CHANGELIST_MAX_SIZE
