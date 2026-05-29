#pragma once
#include <chrono>


class FPS_Locker
{
private:
    std::chrono::steady_clock::time_point m_lastFrameTime;


public:
    int m_fpsLimit;

    FPS_Locker()
    {
        m_lastFrameTime = std::chrono::steady_clock::now();
        m_fpsLimit = 60;
    }

    void Wait()
    {
        OPTICK_EVENT("Fps Waiter");

        using namespace std::chrono;

        auto now = steady_clock::now();
        auto frameDuration = milliseconds(1000 / m_fpsLimit);
        auto elapsed = now - m_lastFrameTime;

        if (elapsed < frameDuration)
        {
           auto sleepTime = duration_cast<milliseconds>(frameDuration - elapsed);
           if (sleepTime.count() > 1)
               std::this_thread::sleep_for(sleepTime);
 
           // Спин-луп для высокой точности
           // while (steady_clock::now() - m_lastFrameTime < frameDuration) 
           // { 
           // }; // активно ждём остаток времени
        }

        m_lastFrameTime = steady_clock::now();
    }
};