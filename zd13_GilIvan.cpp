#include <windows.h>
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>

using namespace std;

struct Bayum {
    long long health = 9000000000;
    int resist = 44;
    int damage = 73843;
    int specialDamage = 150000;
    int attackCooldown = 5;
    int specialCooldown = 10;
};

struct Player {
    long long health = 500000;
    int damage = 12000;
    int specialDamage = 30000;
    int attackCooldown = 2;
    int specialCooldown = 5;
    int defense = 20;
    int dodgeChance = 15;
    char name[64];
    long long totalDamage = 0;
    bool isAlive = true;

    Player(const char* n, int id) {
        snprintf(name, sizeof(name), "%s_%d", n, id);
    }
};

Bayum boss;
vector<Player*> players;
CRITICAL_SECTION cs;
HANDLE bossEvent;
HANDLE playerEvent;
HANDLE gameOverEvent;
bool gameRunning = true;
int activePlayers = 0;

long long CalcPlayerDamage(Player* player) {
    return player->damage * (100 - boss.resist) / 100;
}

long long CalcBossDamage(Player* player, bool isSpecial, int playerCount) {
    long long damage;
    if (isSpecial) {
        damage = boss.specialDamage;
        if (playerCount > 1) {
            damage = damage * (100 - 5 * (playerCount - 1)) / 100;
        }
    }
    else {
        damage = boss.damage;
    }
    return damage * (100 - player->defense) / 100;
}

bool Dodge(Player* player) {
    return (rand() % 100) < player->dodgeChance;
}

DWORD WINAPI BossThread(LPVOID param) {
    cout << "БОСС Родился" << endl;
    cout << "Здоровье босса: " << boss.health << endl;

    int specialCD = 0;

    while (gameRunning) {
        WaitForSingleObject(bossEvent, INFINITE);

        if (!gameRunning || boss.health <= 0) break;

        EnterCriticalSection(&cs);

        int alive = 0;
        for (auto p : players) if (p->isAlive) alive++;

        if (alive == 0) {
            LeaveCriticalSection(&cs);
            break;
        }

        
        if (specialCD <= 0) {
            
            cout << "БОСС НАНОСИТ СПЕЦ. АТАКУ" << endl;

            for (auto p : players) {
                if (p->isAlive) {
                    if (Dodge(p)) {
                        cout << p->name << " увернулся!" << endl;
                        continue;
                    }

                    long long dmg = CalcBossDamage(p, true, alive);
                    p->health -= dmg;

                    if (p->health <= 0) {
                        p->isAlive = false;
                        activePlayers--;
                        cout << p->name << " ПОГИБ! Урон: " << dmg << " Осталось: " << activePlayers << endl;
                    }
                    else {
                        cout << p->name << " получил " << dmg << " урона (HP: " << p->health << ")" << endl;
                    }
                }
            }
            specialCD = boss.specialCooldown;
        }
        else {
           
            vector<Player*> alivePlayers;
            for (auto p : players) if (p->isAlive) alivePlayers.push_back(p);

            if (!alivePlayers.empty()) {
                Player* target = alivePlayers[rand() % alivePlayers.size()];

                if (Dodge(target)) {
                    cout << "Босс атакует " << target->name << " -> УКЛОНЕНИЕ!" << endl;
                }
                else {
                    long long dmg = CalcBossDamage(target, false, 0);
                    target->health -= dmg;

                    if (target->health <= 0) {
                        target->isAlive = false;
                        activePlayers--;
                        cout << "Босс убил " << target->name << "! Урон: " << dmg << " Осталось: " << activePlayers << endl;
                    }
                    else {
                        cout << "Босс ударил " << target->name << " -> урон: " << dmg << " HP: " << target->health << endl;
                    }
                }
            }
        }

        
        if (boss.health <= 0) {
            cout << "БОСС УНИЧТОЖЕН" << endl;
            SetEvent(gameOverEvent);
            LeaveCriticalSection(&cs);
            break;
        }

        if (activePlayers == 0) {
            cout << "ВСЕ ИГРОКИ ПОГИБЛИ" << endl;
            SetEvent(gameOverEvent);
            LeaveCriticalSection(&cs);
            break;
        }

        LeaveCriticalSection(&cs);

        if (specialCD > 0) specialCD--;
        Sleep(1000);
    }

    return 0;
}


DWORD WINAPI PlayerThread(LPVOID param) {
    Player* p = (Player*)param;
    int specialCD = 0;

    cout << p->name << " вступил в бой!" << endl;

    while (gameRunning) {
        WaitForSingleObject(playerEvent, INFINITE);

        if (!gameRunning) break;

        EnterCriticalSection(&cs);

        if (!p->isAlive || boss.health <= 0) {
            LeaveCriticalSection(&cs);
            continue;
        }

        
        long long damage = 0;

        if (specialCD <= 0 && p->specialDamage > 0) {
           
            damage = p->specialDamage * (100 - boss.resist) / 100;
            cout << p->name << " СПЕЦУДАР нанес " << damage << " урона!" << endl;
            specialCD = p->specialCooldown;
        }
        else {
            
            damage = CalcPlayerDamage(p);
            cout << p->name << " атакует -> урон: " << damage << endl;
        }

        p->totalDamage += damage;
        boss.health -= damage;

        

        LeaveCriticalSection(&cs);

        if (specialCD > 0) specialCD--;
        Sleep(p->attackCooldown * 1000);
    }

    return 0;
}


void PrintStats() {
    cout << "\nРезультаты" << endl;

   
    vector<Player*> sorted = players;
    for (int i = 0; i < sorted.size() - 1; i++) {
        for (int j = i + 1; j < sorted.size(); j++) {
            if (sorted[i]->totalDamage < sorted[j]->totalDamage) {
                swap(sorted[i], sorted[j]);
            }
        }
    }

   
    cout << "ТОР-3 ПО УРОНУ:" << endl;
    for (int i = 0; i < 3 && i < sorted.size(); i++) {
        cout << i + 1 << ". " << sorted[i]->name << " - " << sorted[i]->totalDamage << " урона" << endl;
    }

   
    cout << "\nВСЕ ИГРОКИ:" << endl;
    for (auto p : players) {
        cout << p->name << ": " << p->totalDamage << " урона";
        if (!p->isAlive) cout << " (ПОГИБ)";
        cout << endl;
    }

}

int main() {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);
    srand(GetTickCount());

    
    InitializeCriticalSection(&cs);
    bossEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    playerEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    gameOverEvent = CreateEvent(NULL, TRUE, FALSE, NULL);

    
    int playerCount;
    cout << "Сколько игроков (1-10): ";
    cin >> playerCount;
    if (playerCount < 1) playerCount = 1;
    if (playerCount > 10) playerCount = 10;

    activePlayers = playerCount;

   
    for (int i = 0; i < playerCount; i++) {
        players.push_back(new Player("Hero", i + 1));
    }

    cout << "\nМАХЫЧ НАЧИНАЕТСЯ" << endl;
    cout << "Участников: " << playerCount << endl;

    
    HANDLE bossThread = CreateThread(NULL, 0, BossThread, NULL, 0, NULL);

    vector<HANDLE> playerThreads;
    for (auto p : players) {
        playerThreads.push_back(CreateThread(NULL, 0, PlayerThread, p, 0, NULL));
    }

    
    int bossTimer = 0;
    int playerTimer = 0;

    while (true) {
       
        if (WaitForSingleObject(gameOverEvent, 0) == WAIT_OBJECT_0) {
            gameRunning = false;
            break;
        }

        
        if (bossTimer <= 0) {
            SetEvent(bossEvent);
            bossTimer = 1;
        }

        if (playerTimer <= 0) {
            SetEvent(playerEvent);
            playerTimer = 1;
        }

        Sleep(500);

        if (bossTimer > 0) bossTimer--;
        if (playerTimer > 0) playerTimer--;
    }

    
    WaitForSingleObject(bossThread, INFINITE);
    for (auto t : playerThreads) WaitForSingleObject(t, INFINITE);

    
    CloseHandle(bossThread);
    for (auto t : playerThreads) CloseHandle(t);
    CloseHandle(bossEvent);
    CloseHandle(playerEvent);
    CloseHandle(gameOverEvent);

   
    if (boss.health <= 0) {
        cout << "ГЕРОИ ПОБЕДИЛИ" << endl;
    }
    else {
        cout << "БОСС ПОБЕДИЛ" << endl;
    }

    PrintStats();

    
    for (auto p : players) delete p;
    DeleteCriticalSection(&cs);

    
}