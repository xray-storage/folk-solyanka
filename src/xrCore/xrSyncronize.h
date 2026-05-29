#pragma once

// Desc: Simple wrapper for critical section
class XRCORE_API xrCriticalSection
{
public:
	class XRCORE_API raii
	{
	public:
		raii(xrCriticalSection*);
	   ~raii();

	private:
		xrCriticalSection* critical_section;
	};

private:
	xrCriticalSection(xrCriticalSection const & copy) {}; //noncopyable
	void*				pmutex;
public:
    xrCriticalSection	();
    ~xrCriticalSection	();

	void				lock	();
    void				unlock	();
	BOOL				try_lock();
};
 
// SRV Locks

class XRCORE_API xrSRWLock
{
private:
	SRWLOCK smutex;


public:
	xrSRWLock();
	~xrSRWLock();

	void AcquireExclusive();
	void ReleaseExclusive();

	void AcquireShared();
	void ReleaseShared();

	BOOL TryAcquireExclusive();
	BOOL TryAcquireShared();
};
//Write functions guard: lock.AcquireExclusive(); ... lock.ReleaseExclusive();
//Read functions guard: lock.AcquireShared(); ... lock.ReleaseShared();

class XRCORE_API xrSRWLockGuard
{
public:
	xrSRWLockGuard(xrSRWLock& lock, bool shared = false);
	xrSRWLockGuard(xrSRWLock* lock, bool shared = false);
	~xrSRWLockGuard();

private:
	xrSRWLock* lock;
	bool shared;
};

// Spin Locks 

#include <atomic>
#include <thread>
class XRCORE_API RecursiveSpinLock
{
	std::atomic<std::thread::id> owner{ std::thread::id{} };
	std::atomic<int> recursion_count{ 0 };

public:
	void lock();
	void unlock();

	bool isLocked() { return recursion_count.load(std::memory_order_relaxed) > 0; };
};