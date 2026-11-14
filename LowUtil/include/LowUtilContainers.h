#pragma once

#include <EASTL/vector.h>
#include <EASTL/set.h>
#include <EASTL/array.h>
#include <EASTL/map.h>
#include <EASTL/unordered_map.h>
#include <EASTL/optional.h>
#include <EASTL/stack.h>
#include <EASTL/queue.h>
#include <EASTL/span.h>
#include <EASTL/priority_queue.h>
#include <EASTL/string_view.h>
#include <EASTL/functional.h>

#include <EASTL/string.h>

#include <future>
#include <functional>
#include <memory>

#include <shared_mutex>
#include <mutex>

#include "LowUtilMemory.h"

namespace Low {
  namespace Util {
    template <typename T> using List = eastl::vector<T>;

    template <typename T, int S> using Array = eastl::array<T, S>;

    template <typename K, typename V>
    using Map = eastl::map<K, V, eastl::less<K>>;
    template <typename K, typename V>
    using MultiMap = eastl::multimap<K, V, eastl::less<K>>;
    template <typename K, typename V>
    using UnorderedMap = eastl::unordered_map<K, V>;

    template <typename T> using Set = eastl::set<T, eastl::less<T>>;

    template <typename T> using Stack = eastl::stack<T>;
    template <typename T> using Queue = eastl::queue<T>;
    template <typename T> using Deque = eastl::deque<T>;

    template <typename T,
              class _Pr =
                  eastl::less<typename eastl::vector<T>::value_type>>
    using PriorityQueue =
        eastl::priority_queue<T, eastl::vector<T>, _Pr>;

    template <typename T> using Optional = eastl::optional<T>;
    inline constexpr auto EmptyOptional = eastl::nullopt;

    template <typename T> using Span = eastl::span<T>;

    typedef eastl::string String;
    typedef eastl::string_view StringView;

    template <typename T> using Hash = eastl::hash<T>;

    template <typename T> using Future = std::future<T>;
    template <typename T> using Function = std::function<T>;
    template <typename T> using SharedPtr = std::shared_ptr<T>;
    template <typename T> using WeakPtr = std::weak_ptr<T>;
    template <typename T> using UniquePtr = std::unique_ptr<T>;

    template <typename T, typename... TArgs>
    UniquePtr<T> make_unique(TArgs &&...p_Args)
    {
      return std::make_unique<T>(std::forward<TArgs>(p_Args)...);
    }

    template <typename T, typename... TArgs>
    SharedPtr<T> make_shared(TArgs &&...p_Args)
    {
      return std::make_shared<T>(std::forward<TArgs>(p_Args)...);
    }

  } // namespace Util
} // namespace Low
