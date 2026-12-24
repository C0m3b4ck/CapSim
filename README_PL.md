[🇬🇧 English version](README.md)

[![Łączna liczba pobrań](https://img.shields.io/github/downloads/C0m3b4ck/CapSim/total?style=flat-square)](https://github.com/C0m3b4ck/CapSim/releases)
[![Najnowsze wydanie](https://img.shields.io/github/v/release/C0m3b4ck/CapSim?style=flat-square)](https://github.com/C0m3b4ck/CapSim/releases/latest)
[![Licencja: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue?style=flat-square)](LICENSE)

**🇪🇺 Stworzone w Europie 🇪🇺**

# CapSim

Lekki program do symulowania, jak kondensator umiera wskutek przepięcia napięcia. Wpisz wartość (jest też tryb dla początkujących), a następnie obserwuj, jak przebicie rozgrywa się na stronie animacji — z dziennikiem zdarzeń i przewijaniem w tył i w przód.

# Obsługiwane systemy

![Windows x64](https://img.shields.io/badge/Windows-x64-0078D6?style=flat-square)
![Windows x86](https://img.shields.io/badge/Windows-x86-0078D6?style=flat-square)
![Linux](https://img.shields.io/badge/Linux-x64-333333?style=flat-square)

<div align="center">

<img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/2000professional.svg" alt="Windows 2000 Professional" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/xp.svg" alt="Windows XP" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/vista.svg" alt="Windows Vista" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/7.svg" alt="Windows 7" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/8.svg" alt="Windows 8" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/10.svg" alt="Windows 10" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/11.svg" alt="Windows 11" width="96" /><img src="badges/tux.png" alt="Linux" width="96" />

</div>

<sub>Plakietki zgodności pochodzą z <a href="https://github.com/C0m3b4ck/Bookworm-VisualBasic">Bookworm-VisualBasic</a>; są wyłącznie wskaźnikiem wizualnym. CapSim nie jest wspierany ani certyfikowany przez Microsoft.</sub>

Pakiety dla Windows są samodzielne: FLTK jest dołączony statycznie, więc nie
trzeba instalować żadnych DLL ani środowiska uruchomieniowego.

| System | Pakiet |
|---|---|
| Windows 2000 – 11 (32-bit x86) | `CapSim-x86.exe` |
| Windows XP – 11 (x64 legacy) | `CapSim-x64-legacy.exe` |
| Windows Vista – 11 (x64) | `CapSim-x64.exe` |
| Linux x64 | `capsim` |

# Założenia

- Szybki, natywny i offline. FLTK zapewnia minimalne zużycie zasobów. Do działania programu nie jest potrzebny zewnętrzny serwer, API ani strona internetowa.
- Przenośny. Nie wymaga instalatora ani ręcznego zarządzania zależnościami; kompilacje dla Windows są w pełni statyczne.
- Dba o prywatność. Brak zewnętrznych zapytań, śledzenia i telemetrii.
- Interfejs reagujący na zmianę rozmiaru okna, skalujący się od małych okien po duże ekrany

# Funkcje

- Dwie strony: wpisujesz parametry kondensatora, a potem oglądasz animację zniszczenia przepięciowego
- Tryb dla początkujących (zaawansowane wartości wypełnione z góry); parametry zaawansowane: typ (elektrolityczny, tantalowy, ceramiczny, foliowy), ESR, temperatura otoczenia i chłodzenie
- Oś czasu obliczana z wyprzedzeniem i deterministyczna, więc animację można przewijać w tył i w przód
- Dziennik zdarzeń obejmujący cały przebieg — wentylowanie, iskrzenie, wybuch albo przetrwanie
- Do wyboru wygląd kondensatora: aluminium (niebieskie lub czarne), tantal, folia (czerwona) lub ceramika
- Energia zgromadzona (E = C·U²/2) i stosunek napięcia przyłożonego do znamionowego
- Interfejs skalujący cały układ; zmienna `CAPSIM_UI_SCALE` wymusza określony współczynnik skalowania

# Pobieranie

**[Pobierz najnowsze wydanie →](https://github.com/C0m3b4ck/CapSim/releases/latest)**

Windows: uruchom plik `.exe` — niczego nie instalujesz. Linux: `chmod +x capsim && ./capsim`.

# Kompilacja

Źródła FLTK 1.3.11 są dołączone w
[`external_libraries/fltk-1.3.11/`](external_libraries/fltk-1.3.11/), więc
kompilacje krzyżowe dla Windows są samodzielne; kompilacja dla Linux używa
systemowego FLTK (1.3 lub nowszego) przez `fltk-config`. Krzyżowa kompilacja
dla Windows wymaga narzędzi gcc/g++ `x86_64-w64-mingw32-` i
`i686-w64-mingw32-` oraz `cmake`.

```bash
./build.sh                      # Linux -> build/capsim
./compile_windows.sh x64        # Windows Vista+ x64 -> build/CapSim-x64.exe
./compile_windows.sh x64-legacy # Windows XP+ x64 -> build/CapSim-x64-legacy.exe
./compile_windows.sh x86-legacy # Windows 2000+ x86 -> build/CapSim-x86.exe
```

Dla każdego celu Windows jest gotowy skrypt: `build_windows_x64.sh`,
`build_windows_x64_legacy.sh`, `build_windows_x86_legacy.sh`.

Cele legacy są kompilowane tak, by naprawdę *uruchamiały się* na docelowych
systemach: shim nie wpuszcza do tablicy importów API nowszych albo tam
nieobecnych — `GetThreadId`, rodzinę condition-variable / SRWlock z Vista i
szerokie wejścia CRT — a zgodność potwierdza się audytem tablicy importów PE,
a nie uruchomieniem programu.

| Zależność | Wersja | Dołączone źródła | Licencja |
|---|---|---|---|
| FLTK | 1.3.11 | [`external_libraries/fltk-1.3.11/`](external_libraries/fltk-1.3.11/) | LGPL v2 + wyjątki FLTK |

# Autor

Rozpoczęto 24 grudnia 2026 przez C0m3b4ck.

# Błędy

To wydanie beta (`v0.1.0-beta`). Problemy można zgłaszać na GitHubie.

# Licencje

- CapSim: [Apache License 2.0](LICENSE)
- Dołączony FLTK 1.3.11: LGPL v2 + wyjątki FLTK — zob. [`external_libraries/fltk-1.3.11/COPYING`](external_libraries/fltk-1.3.11/COPYING)

# Podziękowania

CapSim częściowo opiera się na pracy projektu FLTK (https://www.fltk.org).
Polityka skalowania interfejsu i układ kompilacji dla starych Windows zostały
przeniesione z [CarCalc](https://github.com/C0m3b4ck/CarCalc). Podziękowania
dla zespołów FLTK i MinGW-w64.