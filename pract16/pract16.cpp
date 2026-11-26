#include <iostream>
#include <Windows.h>

using namespace std;

int main() {
    setlocale(LC_ALL, "Russian");

    HANDLE hStart = CreateEvent(NULL, TRUE, FALSE, L"Local\\RaidStart");
    HANDLE hPause = CreateEvent(NULL, TRUE, FALSE, L"Local\\RaidPause");
    HANDLE hStop = CreateEvent(NULL, TRUE, FALSE, L"Local\\RaidStop");

    if (hStart == NULL || hPause == NULL || hStop == NULL) {
        cout << "Ошибка создания событий: " << GetLastError() << "\n";
        return 1;
    }

    STARTUPINFO si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));

    wchar_t app[] = L"pract16_server.exe";

    if (!CreateProcess(app, NULL, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, NULL, &si, &pi)) {
        cout << "Не удалось запустить сервер, pract16_server.exe должен быть рядом.\n";
        return 1;
    }

    CloseHandle(pi.hThread);

    int cmd;
    bool run = true;

    while (run) {
        cout << "1. Старт сражения\n";
        cout << "2. Пауза\n";
        cout << "3. Продолжить\n";
        cout << "4. Досрочно завершить\n";
        cout << "Выбор: ";
        cin >> cmd;

        switch (cmd) {
        case 1:
            SetEvent(hStart);
            cout << "Сигнал 'Старт' отправлен\n";
            break;
        case 2:
            SetEvent(hPause);
            cout << "Сигнал 'Пауза' отправлен\n";
            break;
        case 3:
            ResetEvent(hPause);
            cout << "Сигнал 'Продолжить' отправлен\n";
            break;
        case 4:
            SetEvent(hStop);
            cout << "Сигнал 'Стоп' отправлен\n";
            run = false;
            break;
        default:
            cout << "Неверная команда\n";
        }
    }

    WaitForSingleObject(pi.hProcess, INFINITE);

    CloseHandle(pi.hProcess);
    CloseHandle(hStart);
    CloseHandle(hPause);
    CloseHandle(hStop);

    system("pause");
}