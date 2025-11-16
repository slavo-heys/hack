# Qt Wi‑Fi Scanner (prosty)

Krótka aplikacja Qt (C++) pokazująca sieci Wi‑Fi w zasięgu po naciśnięciu przycisku "Pokaż sieci".

Wymagania
- Linux z zainstalowanym `nmcli` (część NetworkManager).
- Qt6 (lub zmień `CMakeLists.txt` na Qt5 jeśli potrzebujesz).
- CMake

Budowanie (zsh):

```bash
cd /home/black/hack/qt-wifi-app
````markdown
# Qt Wi‑Fi Scanner (prosty)

Lekka aplikacja desktopowa napisana w C++ z wykorzystaniem Qt (Widgets). Służy do skanowania sieci Wi‑Fi, eksportu wyników i (opcjonalnie) przechwytywania pakietów do plików `.pcap` przy użyciu `tcpdump`.

Funkcje
- Skanowanie sieci Wi‑Fi za pomocą `nmcli` i wyświetlanie w tabeli: SSID, BSSID, kanał, siła sygnału, zabezpieczenia.
- Eksport do CSV, HTML i PDF.
- Historia skanów (zapisywane jako JSON w AppData).
- Opcjonalna anonimizacja BSSID w raportach.
- Przechwytywanie pakietów per‑sieć: przycisk "Przechwyć pakiety" w kolumnie Akcje uruchamia `tcpdump` z filtrem na wybrany BSSID i zapisuje wynik do `.pcap` (konfiguracja: interfejs, nazwa pliku, timeout, limit rozmiaru, pkexec/sudo).

Wymagania
- Linux z zainstalowanym `nmcli` (część NetworkManager).
- `tcpdump` jeżeli chcesz korzystać z funkcji przechwytywania (.pcap).
- Qt6 (projekt ma fallback/zmiany możliwe do Qt5 — zobacz `CMakeLists.txt`).
- CMake, kompilator C++ (gcc/clang) i narzędzia deweloperskie Qt.

Budowanie

```bash
cd /home/black/hack/qt-wifi-app
cmake -S . -B build
cmake --build build --parallel
```

Jeśli CMake nie znajduje Qt, wskaż ścieżkę do instalacji Qt:

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/lib/cmake
cmake --build build --parallel
```

Uruchamianie

```bash
./build/qt_wifi_scanner
```

Praca z przechwytywaniem (.pcap)
- Przycisk "Przechwyć pakiety" pojawia się w ostatniej kolumnie dla każdej sieci.
- Po kliknięciu otworzy się dialog, w którym wybierzesz interfejs (lista interfejsów pobierana z `/sys/class/net`, tylko te z `operstate == up`), nazwę pliku (domyślnie: `SSID_BSSID_timestamp.pcap`), timeout (sekundy, 0 = bez limitu), maksymalny rozmiar pliku (MB, 0 = bez limitu) oraz czy uruchomić `tcpdump` z uprawnieniami (`pkexec` preferowany, fallback `sudo`).
- Aplikacja uruchamia `tcpdump` poprzez `QProcess`. Uwaga: `tcpdump` zwykle wymaga uprawnień roota. Jeśli używasz `sudo` z GUI, prompt z hasłem może nie pojawić się poprawnie; `pkexec` jest polecany dla GUI.
- Jeśli ustawisz limit rozmiaru `-C`, `tcpdump` będzie rotował pliki (tworzy kolejno numerowane pliki).
- Timeout automatycznie zatrzyma `tcpdump` po upływie czasu.

Bezpieczeństwo i uprawnienia
- Przechwytywanie ruchu radiowego może być inwazyjne i wymaga autoryzacji. Upewnij się, że masz prawo do przeprowadzania przechwytywania sieci (uzyskanie zgody właściciela). Aplikacja zawiera dialog zgody (Portfel zgód) jako pomoc.
- Dla trybu monitor (802.11) musisz ręcznie ustawić interfejs w tryb monitor (np. `ip link set wlan0 down; iw dev wlan0 set monitor control; ip link set wlan0 up`) — aplikacja tego nie przełącza automatycznie.

Troubleshooting
- Błędy przy uruchamianiu `tcpdump`: sprawdź, czy `tcpdump` jest zainstalowany i czy masz odpowiednie uprawnienia. Wypróbuj polecenie ręcznie w terminalu:

```bash
sudo tcpdump -i wlan0 -w /tmp/test.pcap ether host AA:BB:CC:DD:EE:FF
```

- Jeśli `nmcli` nie jest dostępne, aplikacja nie będzie mogła skanować — zainstaluj NetworkManager lub rozszerz parser/źródło (np. `iw`/`iwlist`).

Pliki i lokalizacje
- Historia i pliki zgody są zapisywane w lokalizacji `QStandardPaths::AppDataLocation` (np. `~/.local/share/<app>`).

Dalszy rozwój (TODO)
- OUI vendor lookup (mapowanie BSSID → vendor).
- Heatmapa kanałów (wykresy, QtCharts).
- Harmonogram zadań (zadania w tle).

Kontakt / testowanie
- Aplikacja powstała jako narzędzie testowe. Jeżeli coś nie działa (szczególnie przechwytywanie `.pcap`), uruchom ją z terminala i wklej wyjście z błędów — pomogę z debugowaniem.

````

