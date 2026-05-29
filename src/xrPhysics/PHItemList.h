#pragma once

template<class T>
class CPHItemList
{
	std::list<T*> items;

public:
	using iterator = typename std::list<T*>::iterator;

	CPHItemList() = default;

	u16 count() const {
		return static_cast<u16>(items.size());
	}

	void push_back(T* item) {
		items.push_back(item);
	}

	void move_items(CPHItemList<T>& source_list) {
		items.splice(items.end(), source_list.items);
	}

	void erase(iterator it) {
		items.erase(it);
	}

	void empty() {
		items.clear();
	}

	iterator begin() { return items.begin(); }
	iterator end() { return items.end(); }
};

template<class T>
class CPHItemStack : 	public CPHItemList<T>
{
public:	
	void			push_back		(T* item)	
	{
		item->stack_pos=size;
		CPHItemList<T>::push_back(item);
	}
};

