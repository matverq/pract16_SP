#include <iostream>
#include <Windows.h>
#include <ctime>
#include <cstdlib>
#include <string>

using namespace std;

const int MAX_PLAYERS = 10;

struct Bayum {
    long long health = 2200000;
    int resist = 44;
    int damage = 73843;
    int specialDamage = 150000;
    int attackCooldown = 5000;
    int specialCooldown = 10000;
};

struct Player {
    long long health = 500000;
    int damage = 12000;
    int specialDamage = 30000;
    int attackCooldown = 2000;
    int specialCooldown = 5000;
    int defense = 20;
    int dodgeChance = 15;
    char name[64];
    long long totalDmg = 0;
};

Bayum b;
Player p[MAX_PLAYERS];
int pCount = 0;
bool Finish = false;

CRITICAL_SECTION cs;
HANDLE hStart, hPause, hStop;
HANDLE hBossNormal[MAX_PLAYERS];
HANDLE hBossSpecial;

int currentSpecDmg = 0;

DWORD WaitTurn() {
    DWORD pTime = 0;
    if (WaitForSingleObject(hPause, 0) == WAIT_OBJECT_0) {
        DWORD pStart = GetTickCount();
        while (WaitForSingleObject(hPause, 0) == WAIT_OBJECT_0) {
            if (WaitForSingleObject(hStop, 0) == WAIT_OBJECT_0) {
                Finish = true;
                break;
            }
            Sleep(50);
        }
        pTime = GetTickCount() - pStart;
    }
    return pTime;
}

DWORD WINAPI BossThread(LPVOID lpParam) {
    WaitForSingleObject(hStart, INFINITE);

    DWORD lastNorm = GetTickCount();
    DWORD lastSpec = GetTickCount();

    while (!Finish) {
        DWORD pauseTime = WaitTurn();
        if (Finish) break;

        lastNorm += pauseTime;
        lastSpec += pauseTime;

        DWORD now = GetTickCount();

        if (now - lastNorm >= b.attackCooldown) {
            EnterCriticalSection(&cs);
            int alive = 0;
            int aliveInd[MAX_PLAYERS];
            for (int i = 0; i < pCount; i++) {
                if (p[i].health > 0) aliveInd[alive++] = i;
            }

            if (alive > 0) {
                int target = aliveInd[rand() % alive];
                SetEvent(hBossNormal[target]);
                cout << "(Босс) Обычная атака по " << p[target].name << "\n";
            }
            LeaveCriticalSection(&cs);
            lastNorm = now;
        }

        if (now - lastSpec >= b.specialCooldown) {
            bool doSpec = false;
            EnterCriticalSection(&cs);
            int alive = 0;
            for (int i = 0; i < pCount; i++) {
                if (p[i].health > 0) alive++;
            }

            if (alive > 0) {
                doSpec = true;
                lastSpec = now;

                int base = b.specialDamage;
                if (alive > 1) {
                    base = base * (100 - 5 * (alive - 1)) / 100;
                }
                currentSpecDmg = base;
            }
            LeaveCriticalSection(&cs);

            if (doSpec) {
                SetEvent(hBossSpecial);
                cout << "(Босс) Специальная атака по всем\n";
                Sleep(100);
                ResetEvent(hBossSpecial);
            }
        }
        Sleep(10);
    }
    return 0;
}

DWORD WINAPI PlayerThread(LPVOID lpParam) {
    Player* pl = (Player*)lpParam;
    int id = (int)(pl - p);

    WaitForSingleObject(hStart, INFINITE);

    DWORD lastNorm = GetTickCount();
    DWORD lastSpec = GetTickCount();

    while (!Finish) {
        DWORD pauseTime = WaitTurn();
        if (Finish) break;

        lastNorm += pauseTime;
        lastSpec += pauseTime;

        EnterCriticalSection(&cs);

        if (pl->health <= 0) {
            LeaveCriticalSection(&cs);
            Sleep(100);
            continue;
        }
        if (b.health <= 0) {
            LeaveCriticalSection(&cs);
            break;
        }

        DWORD now = GetTickCount();

        if (now - lastNorm >= pl->attackCooldown) {
            int dmg = pl->damage * (100 - b.resist) / 100;
            b.health -= dmg;
            pl->totalDmg += dmg;
            cout << "(Время: " << now << ") " << pl->name << " бьет босса на " << dmg << "\n";
            lastNorm = now;
        }

        if (now - lastSpec >= pl->specialCooldown) {
            int dmg = pl->specialDamage * (100 - b.resist) / 100;
            b.health -= dmg;
            pl->totalDmg += dmg;
            cout << "(Время: " << now << ") " << pl->name << " использует супер удар на " << dmg << "\n";
            lastSpec = now;
        }
        LeaveCriticalSection(&cs);

        HANDLE events[2] = { hBossNormal[id], hBossSpecial };
        DWORD waitRes = WaitForMultipleObjects(2, events, FALSE, 0);

        if (waitRes == WAIT_OBJECT_0 || waitRes == WAIT_OBJECT_0 + 1) {
            EnterCriticalSection(&cs);
            int chance = rand() % 100;
            if (chance < pl->dodgeChance) {
                cout << "(Время: " << GetTickCount() << ") " << pl->name << " уклонился\n";
            }
            else {
                int baseDmg = (waitRes == WAIT_OBJECT_0) ? b.damage : currentSpecDmg;

                int finalDmg = baseDmg * (100 - pl->defense) / 100;
                pl->health -= finalDmg;
                cout << "(Время: " << GetTickCount() << ") " << pl->name << " получил " << finalDmg << " урона. HP: " << pl->health << "\n";
                if (pl->health <= 0) {
                    cout << "--- " << pl->name << " погиб ---\n";
                }
            }
            LeaveCriticalSection(&cs);
        }
        Sleep(10);
    }
    return 0;
}

int main() {
    setlocale(LC_ALL, "Russian");
    srand((unsigned int)time(NULL));

    hStart = OpenEvent(EVENT_ALL_ACCESS, FALSE, L"Local\\RaidStart");
    hPause = OpenEvent(EVENT_ALL_ACCESS, FALSE, L"Local\\RaidPause");
    hStop = OpenEvent(EVENT_ALL_ACCESS, FALSE, L"Local\\RaidStop");

    if (!hStart || !hPause || !hStop) {
        cout << "События не найдены, запустите pract16 (Управление рейдом)\n";
        return 1;
    }

    cout << "Введите количество игроков (1-10): ";
    cin >> pCount;
    if (pCount < 1) pCount = 1;
    if (pCount > 10) pCount = 10;

    for (int i = 0; i < pCount; i++) {
        sprintf_s(p[i].name, "Player%d", i + 1);
        wchar_t evName[64];
        swprintf_s(evName, L"Local\\HitPlayer%d", i);
        hBossNormal[i] = CreateEvent(NULL, FALSE, FALSE, evName);
    }
    hBossSpecial = CreateEvent(NULL, TRUE, FALSE, L"Local\\HitSpecial");

    InitializeCriticalSection(&cs);

    HANDLE thBoss = CreateThread(NULL, 0, BossThread, NULL, 0, NULL);

    HANDLE thPlayers[MAX_PLAYERS];
    for (int i = 0; i < pCount; i++) {
        thPlayers[i] = CreateThread(NULL, 0, PlayerThread, &p[i], 0, NULL);
    }

    cout << "Сервер готов, ожидание сигнала Старт от управления\n";

    DWORD startTime = GetTickCount();

    while (!Finish) {
        if (WaitForSingleObject(hStop, 0) == WAIT_OBJECT_0) {
            Finish = true;
            break;
        }

        EnterCriticalSection(&cs);
        bool allDead = true;
        for (int i = 0; i < pCount; i++) {
            if (p[i].health > 0) allDead = false;
        }
        if (allDead || b.health <= 0) {
            Finish = true;
        }
        LeaveCriticalSection(&cs);
        Sleep(100);
    }

    SetEvent(hStop);

    for (int i = 0; i < pCount; i++) {
        WaitForSingleObject(thPlayers[i], INFINITE);
        CloseHandle(thPlayers[i]);
        CloseHandle(hBossNormal[i]);
    }
    WaitForSingleObject(thBoss, INFINITE);

    DWORD duration = (GetTickCount() - startTime) / 1000;

    cout << "\n--- Бой окончен ---\n";
    if (b.health <= 0) {
        cout << "Победили игроки\n";
    }
    else {
        bool allDead = true;
        for (int i = 0; i < pCount; i++) if (p[i].health > 0) allDead = false;

        if (allDead) {
            cout << "Победил босс\n";
        }
        else {
            cout << "Бой прерван\n";
        }
    }
    cout << "Продолжительность боя: " << duration << " секунд\n";

    Player topPlayers[MAX_PLAYERS];
    for (int i = 0; i < pCount; i++) {
        topPlayers[i] = p[i];
    }

    for (int i = 0; i < pCount - 1; i++) {
        for (int j = 0; j < pCount - i - 1; j++) {
            if (topPlayers[j].totalDmg < topPlayers[j + 1].totalDmg) {
                Player temp = topPlayers[j];
                topPlayers[j] = topPlayers[j + 1];
                topPlayers[j + 1] = temp;
            }
        }
    }

    cout << "\nТоп игроков по урону:\n";
    int showCount = (pCount < 3) ? pCount : 3;
    for (int i = 0; i < showCount; i++) {
        cout << i + 1 << ". " << topPlayers[i].name << " - " << topPlayers[i].totalDmg << "\n";
    }

    DeleteCriticalSection(&cs);
    CloseHandle(thBoss);
    CloseHandle(hBossSpecial);
    CloseHandle(hStart);
    CloseHandle(hPause);
    CloseHandle(hStop);

    system("pause");
    return 0;
}