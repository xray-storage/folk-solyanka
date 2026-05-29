#pragma once

#pragma once
#include <new>

template<class K, class T, class allocator = xr_allocator>
class FixedMAP
{
	enum { SG_REALLOC_ADVANCE = 64 };

public:

	struct TNode
	{
		K key;
		T val;
		TNode* left = nullptr;
		TNode* right = nullptr;
	};

private:

	TNode* nodes = nullptr;
	u32 pool = 0;
	u32 limit = 0;

private:

	void destroy_nodes()
	{
		for (u32 i = 0; i < pool; ++i)
			nodes[i].~TNode();
	}

	void Realloc()
	{
		u32 newLimit = limit + SG_REALLOC_ADVANCE;

		TNode* newNodes = (TNode*)allocator::alloc(sizeof(TNode) * newLimit);

		for (u32 i = 0; i < pool; ++i)
		{
			TNode* oldNode = nodes + i;
			TNode* newNode = newNodes + i;

			new (newNode) TNode(std::move(*oldNode));

			if (oldNode->left)
			{
				size_t id = oldNode->left - nodes;
				newNode->left = newNodes + id;
			}

			if (oldNode->right)
			{
				size_t id = oldNode->right - nodes;
				newNode->right = newNodes + id;
			}
		}

		destroy_nodes();

		if (nodes)
			allocator::dealloc(nodes);

		nodes = newNodes;
		limit = newLimit;
	}

	TNode* Alloc(const K& key)
	{
		if (pool == limit)
			Realloc();

		TNode* node = nodes + pool;

		new (node) TNode{ key, T{}, nullptr, nullptr };

		pool++;
		return node;
	}

	TNode* CreateChild(TNode*& parent, const K& key)
	{
		size_t id = parent - nodes;

		TNode* N = Alloc(key);

		parent = nodes + id;

		return N;
	}

public:

	FixedMAP() = default;

	~FixedMAP()
	{
		destroy();
	}

	void destroy()
	{
		if (!nodes)
			return;

		destroy_nodes();
		allocator::dealloc(nodes);

		nodes = nullptr;
		pool = 0;
		limit = 0;
	}
	 
	void clear()
	{
		for (u32 i = 0; i < pool; ++i)
			nodes[i].~TNode();

		pool = 0;
	}

	// COPY

	FixedMAP(const FixedMAP& other)
	{
		*this = other;
	}

	FixedMAP& operator=(const FixedMAP& other)
	{
		if (this == &other)
			return *this;

		destroy();

		limit = other.limit;
		pool = other.pool;

		nodes = (TNode*)allocator::alloc(sizeof(TNode) * limit);

		for (u32 i = 0; i < pool; ++i)
		{
			const TNode* oldNode = other.nodes + i;
			TNode* newNode = nodes + i;

			new (newNode) TNode(*oldNode);

			if (oldNode->left)
			{
				size_t id = oldNode->left - other.nodes;
				newNode->left = nodes + id;
			}

			if (oldNode->right)
			{
				size_t id = oldNode->right - other.nodes;
				newNode->right = nodes + id;
			}
		}

		return *this;
	}

public:

	TNode* insert(const K& k)
	{
		if (!pool)
			return Alloc(k);

		TNode* node = nodes;

		while (true)
		{
			if (k < node->key)
			{
				if (node->left)
				{
					node = node->left;
					continue;
				}

				TNode* N = CreateChild(node, k);
				node->left = N;
				return N;
			}

			if (k > node->key)
			{
				if (node->right)
				{
					node = node->right;
					continue;
				}

				TNode* N = CreateChild(node, k);
				node->right = N;
				return N;
			}

			return node;
		}
	}

	TNode* insert(const K& k, const T& v)
	{
		TNode* N = insert(k);
		N->val = v;
		return N;
	}

	TNode* find(const K& key)
	{
		if (!pool)
			return nullptr;

		TNode* node = nodes;

		while (node)
		{
			if (key < node->key)
				node = node->left;
			else if (key > node->key)
				node = node->right;
			else
				return node;
		}

		return nullptr;
	}

public:

	TNode* begin() { return nodes; }
	TNode* end() { return nodes + pool; }

	u32 size() const { return pool; }

	T& operator[](const K& key)
	{
		return insert(key)->val;
	}
};

template<class K, class allocator = xr_allocator>
class FixedSet : public FixedMAP<K, void*, allocator> {
	// Переопределить необходимые методы
};
 