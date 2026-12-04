#pragma once

#include "Shark/Core/Base.h"

namespace Shark::stl {

	template <class _Ty>
	concept transparent = requires { typename _Ty::is_transparent; };

	struct Hasher
	{
		template<typename T>
		static uint64_t operator()(const T& value)
		{
			return std::hash<T>{}(value);
		}

		using is_transparent = int;
	};

	template<typename T>
	using allocator = std::allocator<T>;

	template<
		typename Key,
		typename T,
		typename Hash = Hasher,
		typename KeyEqual = std::ranges::equal_to,
		typename Allocator = allocator<std::pair<const Key, T>>
	>
	class unordered_map : public std::unordered_map<Key, T, Hash, KeyEqual, Allocator>
	{
	public:
		using base = std::unordered_map<Key, T, Hash, KeyEqual, Allocator>;

		static constexpr bool is_transparent = transparent<Hash> && transparent<KeyEqual>;

	public:
		template<typename K>
			requires is_transparent
		auto& at(this auto& self, const K& key)
		{
			return self.find(key)->second;
		}

	};

}
