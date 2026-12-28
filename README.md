# Pitagoras 2000 – nowa wersja

Program **Pitagoras 2000** firmy Nahlik Soft (Windows 3.1/95, 2000 r.), multimedialny kurs
matematyki dla szkół, napisany od nowa dla współczesnych systemów Windows, Linux i macOS. Zachowuje
wygląd i zasady oryginału: zadania ze wskazówkami i sprawdzaniem odpowiedzi, Podręcznik
z przykładami, testy, wyniki uczniów z wykresami, pomoc i Pomocnika.

To niezależny projekt, niezwiązany z firmą Nahlik Soft. **Nie zawiera żadnych plików oryginału**:
zadań, obrazków, dźwięków ani tekstów. Do działania potrzebna jest własna, zainstalowana kopia
programu Pitagoras 2000; ta wersja tylko czyta jej folder i nigdy niczego w nim nie zapisuje.

![Okno główne z listą tematów](docs/images/main.png)

![Zadanie z ułamkami i otwartym oknem Wskazówki](docs/images/exercise.png)

Zrzuty ekranu pokazują tę wersję z danymi z własnej kopii oryginału; widoczna na nich grafika i treść
zadań należą do autorów Pitagorasa 2000.

## Pobieranie

Gotowe pakiety są na stronie **Releases** repozytorium:

- **Latest** (`build-…`, z numerem commita): zbudowany automatycznie z najnowszej wersji kodu po
  przejściu wszystkich testów; każdy następny zastępuje poprzedni,
- **vX.Y.Z**: wydanie z numerem wersji, jeśli już jakieś jest.

| System | Plik | Jak uruchomić |
|---|---|---|
| Windows 10 lub nowszy, 64-bitowy | `pitagoras-…-windows-x64.zip` | Rozpakuj archiwum w dowolnym miejscu i uruchom `pitagoras.exe`. Program nie jest podpisany, więc może pojawić się ostrzeżenie SmartScreen: wybierz *Więcej informacji → Uruchom mimo to*. |
| macOS 12 lub nowszy (Apple silicon i Intel) | `pitagoras-…-macos.dmg` | Otwórz obraz dysku i przeciągnij **pitagoras** do folderu Aplikacje. Program nie jest notaryzowany (projekt nie ma konta deweloperskiego Apple), więc system zablokuje pierwsze uruchomienie: otwórz *Ustawienia systemowe → Prywatność i ochrona* i kliknij *Otwórz mimo to* albo wpisz w Terminalu `xattr -dr com.apple.quarantine /Applications/pitagoras.app`. |
| Linux, x86-64 (glibc 2.35 lub nowszy, np. Ubuntu 22.04) | `pitagoras-…-linux-x86_64.AppImage` | Nadaj plikowi prawo wykonywania (`chmod +x`) i uruchom go. Potrzebny jest FUSE 2 (`libfuse2`); bez niego uruchom plik z opcją `--appimage-extract-and-run`. |

## Pierwsze uruchomienie

Program poprosi o wskazanie folderu z zainstalowanym Pitagorasem 2000, czyli tego, w którym są
`Pit2000.exe`, `CONTROL.DAT`, `GPH.RES` oraz `PIT-P.BNK` lub `PIT-L.BNK`. Zapamięta go i zapyta
ponownie tylko wtedy, gdy folder zniknie lub zostanie przeniesiony.

Instalator oryginału działa tylko w systemie Windows. W Linuksie i macOS skopiuj zainstalowany folder
z komputera z Windows albo zainstaluj program przez Wine i wskaż folder wewnątrz prefiksu Wine.

`pitagoras --data FOLDER` używa innego folderu, tylko w tym jednym uruchomieniu.

## Korzystanie z programu

Program działa jak oryginał: wybierz ucznia, a potem temat w oknie Tematy (Zadania, Podręcznik,
Testy).

- **Klawisze funkcyjne** działają, gdy aktywne jest okno główne (kliknij jego tło): F2 Wyniki ogólne,
  F3 Bieżąca sesja, F4 Postępy w nauce, F5 Notatnik, F6 Zakres, F7 Wybór ucznia, F8 włącza i wyłącza
  dźwięk, F9 O programie. F1 otwiera pomoc w pozostałych oknach programu.
- **Notatnik, Kalkulator i edytor rysunków** to programy systemowe: edytor tekstu, kalkulator
  i program graficzny.

Czego nie było w oryginale:

- W oknach dialogowych Escape zamyka okno, Tab przechodzi między jego elementami, a spacja naciska
  wybrany przycisk.
- Podręcznik i Wskazówki można przewijać kółkiem myszy.
- Okno Tematy dopasowuje wysokość do okna głównego, gdy zmienisz jego rozmiar.
- Program pamięta między uruchomieniami położenie i rozmiar okna głównego, ostatniego ucznia oraz
  ustawienia dźwięku, Pomocnika i tła.

Na ekranach o dużej rozdzielczości okna są skalowane przez liczbę całkowitą (1, 2, 3, …), żeby grafika
oryginału pozostała ostra. Przy skalowaniu ekranu 125 % lub 150 % okna zachowują więc oryginalną
wielkość. Zmienna środowiskowa `QT_SCALE_FACTOR_ROUNDING_POLICY=PassThrough` włącza skalowanie
dokładnie takie jak w systemie.

## Gdzie są zapisywane dane

Lista uczniów i ich wyniki to osobne pliki w formatach oryginału, poza jego folderem:

- Windows: `%APPDATA%\pitagoras-re\Pitagoras\students`
- macOS: `~/Library/Application Support/pitagoras-re/Pitagoras/students`
- Linux: `~/.local/share/pitagoras-re/Pitagoras/students`

Ustawienia programu są tam, gdzie dany system trzyma ustawienia aplikacji, pod nazwą
`pitagoras-re/Pitagoras`.

## Budowanie ze źródeł

Potrzebne są CMake 3.21 lub nowszy, Ninja, kompilator C++20 i Qt 6.5 lub nowsze (Widgets,
PrintSupport oraz Multimedia do odtwarzania dźwięku).

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
build/app/pitagoras
```

Z opcją `-DPIT_BUILD_APP=OFF` powstaje, bez Qt, sama biblioteka z narzędziem wiersza poleceń
`pit-tool`. Tworzenie pakietów opisuje [docs/packaging.md](docs/packaging.md).

## Jak powstał ten program

Kod napisano na podstawie zasad spisanych w folderze `docs/` (po angielsku). Pochodzą one z plików
danych oryginału, z obserwacji jego działania pod Wine i z analizy pliku wykonywalnego; żaden fragment
kodu nie został przetłumaczony z oryginału. Plan i stan prac opisuje [docs/PLAN.md](docs/PLAN.md),
a zasady pracy [docs/PORTING_GUIDELINES.md](docs/PORTING_GUIDELINES.md). `tools/check.sh` uruchamia
wszystkie testy; część z nich wymaga kopii oryginału w folderze `Pitagoras 2000/`.

## Licencja

GPL-3.0-or-later ([LICENSE](LICENSE)). Program zawiera czcionkę System z projektu Wine
(`third_party/wine-fonts`, LGPL-2.1-or-later); jej licencja, lista autorów i źródło są w każdym
pakiecie. Sam Pitagoras 2000 należy do swoich autorów i nie jest częścią tego projektu.
