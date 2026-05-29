#include "stdafx.h"
 
xrCriticalSection::xrCriticalSection	()
{
	pmutex							= xr_alloc<CRITICAL_SECTION>(1);
	InitializeCriticalSection		( (CRITICAL_SECTION*)pmutex	);
}

xrCriticalSection::~xrCriticalSection	()
{
	DeleteCriticalSection			( (CRITICAL_SECTION*)pmutex	);
	xr_free							( pmutex		);
}
 
void	xrCriticalSection::lock	()
{
	EnterCriticalSection			( (CRITICAL_SECTION*)pmutex );
}

void	xrCriticalSection::unlock	()
{
	LeaveCriticalSection			( (CRITICAL_SECTION*)pmutex );
}

BOOL	xrCriticalSection::try_lock	()
{
	return TryEnterCriticalSection	( (CRITICAL_SECTION*)pmutex );
}

xrCriticalSection::raii::raii		(xrCriticalSection* critical_section) 
									: critical_section(critical_section) 
{
	VERIFY(critical_section);
	critical_section->lock();
}

xrCriticalSection::raii::~raii		()
{ 
	critical_section->unlock(); 
}


xrSRWLock::xrSRWLock()
{
    InitializeSRWLock(&smutex);
}

xrSRWLock::~xrSRWLock()
{
}

void xrSRWLock::AcquireExclusive()
{
    AcquireSRWLockExclusive(&smutex);
}

void xrSRWLock::ReleaseExclusive()
{
    ReleaseSRWLockExclusive(&smutex);
}

void xrSRWLock::AcquireShared()
{
    AcquireSRWLockShared(&smutex);
}

void xrSRWLock::ReleaseShared()
{
    ReleaseSRWLockShared(&smutex);
}

BOOL xrSRWLock::TryAcquireExclusive()
{
    return TryAcquireSRWLockExclusive(&smutex) ? TRUE : FALSE;
}

BOOL xrSRWLock::TryAcquireShared()
{
    return TryAcquireSRWLockShared(&smutex) ? TRUE : FALSE;
}


xrSRWLockGuard::xrSRWLockGuard(xrSRWLock* lock, bool shared) : lock(lock), shared(shared)
{
    if (shared)
        lock->AcquireShared();
    else
        lock->AcquireExclusive();
}

xrSRWLockGuard::xrSRWLockGuard(xrSRWLock& lock, bool shared) : lock(&lock), shared(shared)
{
    if (shared)
        lock.AcquireShared();
    else
        lock.AcquireExclusive();
}

xrSRWLockGuard::~xrSRWLockGuard()
{
    if (shared)
        lock->ReleaseShared();
    else
        lock->ReleaseExclusive();
}


void RecursiveSpinLock::lock()
{
    // csMutex.lock();
    auto self_id = std::this_thread::get_id();

    if (owner.load(std::memory_order_acquire) == self_id) {
        // Рекурсивный захват
        recursion_count.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    // Попытка захватить лок у другого потока
    // OPTICK_EVENT("RecursiveSpinLock");
    while (true)
    {
        std::thread::id no_thread;
        if (owner.compare_exchange_strong(no_thread, self_id, std::memory_order_acquire))
        {
            // Захватили лок
            recursion_count.store(1, std::memory_order_release);
            return;
        }

        // Ждем и пытаемся снова
        // std::this_thread::yield();   ~= 1-15ms (Смотря скок сожрет планировщик)
        // _mm_pause();                // ~= 10 тактов ожидание
    }
}

void RecursiveSpinLock::unlock()
{
    // csMutex.unlock();
    auto self_id = std::this_thread::get_id();
    if (owner.load(std::memory_order_acquire) != self_id)
    {
        FATAL("unlock from thread that does not own the lock");
    }

    int count = recursion_count.load(std::memory_order_relaxed);
    if (count > 1) {
        recursion_count.store(count - 1, std::memory_order_relaxed);
    }
    else
    {
        recursion_count.store(0, std::memory_order_relaxed);
        owner.store(std::thread::id{}, std::memory_order_release);
    }
}