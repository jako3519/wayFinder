# Wayfinder

DIY GPS-cykelcomputer til Waveshare ESP32-S3-Touch-LCD-2.8 og en Android-app. Enheden og appen hedder Wayfinder. Firmware og PC-simulator kører den samme app-kode. Boardet er måske ikke ankommet endnu, så den fulde løkke kan testes med simulatoren.

Skærmbilleder fra simulatoren:

![Turskærm](docs/screenshots/ride.png)

![Navigation](docs/screenshots/nav.png)

## Hvad der virker

- Simulator 240×320 med mus som touch, piletaster eller A/D til skærmskift, og GPX-afspilning. UI’et er altid 240×320 logiske pixels, samme som boardet. `--real-size` skalerer vinduet, så skærmen måler cirka 43,2 × 57,6 mm på den aktuelle skærm. `--scale N` overstyrer størrelsen. Uden de flag åbner vinduet i 2×, eller mindre hvis skærmen ikke er høj nok. På Windows kan simulatoren hentes som zip og startes med `start-simulator.bat`, som bruger `--real-size`.
- Offlinekort fra `data/aarhus.vmap`, en kompakt vektorfil med veje, vand og parker. Enheden tegner kortet selv, så linjerne forbliver skarpe når kortet drejer med kørselsretningen. Gadenavne tegnes opret. Indstillinger skifter mellem kurs-op og nord-op. Rasterfliser bruges kun hvis vektorfilen mangler. Filen er 326 KB for Aarhus. Simulatoren tegner et kortbillede på cirka 1,7 ms. På ESP32-S3 med 8 MB PSRAM er skønnet 20–30 billeder i sekundet, fordi stregerne tegnes med flydende tal og kortfilen ligger i PSRAM.
- Turn-by-turn: næste sving, afstand til sving, gadenavn når `roads.txt` ligger klar, resterende distance, ETA og “uden for rute” ved mere end 45 m.
- Optagelse til GPX med start, pause, stop og lap. Filen kan uploades til Garmin Connect eller Strava.
- Simulatoren viser falske puls-, kadence- og effektsensorer.
- Android-appen forbinder til simulatoren over TCP med samme rammer som BLE, importerer GPX, planlægger en rute og viser live turdata.
- Sprog kan vælges på computeren under **Menu → Sprog** (Dansk / English) og i appen under **Indstil → Sprog** (System / Dansk / English). Valget gemmes og skifter med det samme. Appen sender sproget til computeren over BLE eller TCP, så telefon og computer matcher. Simulatoren kan også startes med `--lang da` eller `--lang en`. Første start er dansk.
- Firmware til ESP32-S3 bygger med ESP-IDF 5.5. Display, touch, GNSS, SD og BLE på det rigtige board er ikke afprøvet her.

## Det du skal bruge på Windows

- Til at køre simulatoren: kun Windows. Hent zip-filen og dobbeltklik.
- Git Bash, hvis du selv vil bygge
- Android Studio med `JAVA_HOME` sat til den medfølgende JBR 21, fx  
  `C:\Program Files\Android\Android Studio\jbr`
- Samsung Galaxy S24 på samme Wi-Fi som PC’en
- Til at bygge simulatoren selv: [WSL Ubuntu](https://learn.microsoft.com/windows/wsl/install) **eller** MSYS2

PC’en i denne opgave har ikke en Bluetooth-peripheral, som telefonen kan finde. Simulatoren lytter derfor på TCP-port 8765 og bruger de samme beskeder som BLE. Den rigtige cykelcomputer bruger BLE.

## 1. Hent repoet

```bash
git clone https://github.com/jako3519/wayFinder.git
cd wayFinder
```

## 2. Start simulatoren

### Windows: download og kør

1. Hent [wayfinder-simulator-windows.zip](https://github.com/jako3519/wayFinder/releases/download/simulator-windows/wayfinder-simulator-windows.zip).
2. Pak zip-filen ud.
3. Dobbeltklik på `start-simulator.bat`.

Mappen indeholder `bike_sim.exe`, `SDL2.dll`, `SDL3.dll`, `tiles`, `data/aarhus.gpx`, `data/roads.txt` og `data/aarhus.vmap`. Hvis `bike_sim.exe` stadig har brug for den, ligger `libwinpthread-1.dll` ved siden af. `start-simulator.bat` åbner skærmen i fysisk størrelse, cirka 43 × 58 mm, og afspiller Aarhus-ruten. Den lille `DEMO`/`STOP`-knap i statuslinjen kan stoppe eller genstarte turen. Samme zip ligger som artifact `wayfinder-simulator-windows` på pull requests, indtil den faste release findes på `main`.

### WSL

```bash
sudo apt update
sudo apt install -y build-essential cmake libsdl2-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/bike_sim --gpx data/aarhus.gpx --speed 8 --tiles tiles --rides rides
```

### MSYS2 MinGW 64-bit

```bash
pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-SDL2
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/bike_sim.exe --gpx data/aarhus.gpx --speed 8 --tiles tiles --rides rides
```

Et vindue åbner med den 240×320 store skærm. GPX-filen afspilles, så positionen kører rundt i Aarhus, og distance og tid tæller med. Stryg eller brug venstre/højre for at skifte mellem Tur, Navigation, Sensorer og Indstillinger. Stryg op på turskærmen for REC, PAUSE og LAP. Hold et datafelt nede for at skifte det, eller brug **Datafelter** under Indstillinger. I simulatoren virker også tasterne R, P og L. Kortdata © OpenStreetMap, ODbL står på indstillingsskærmen.

Find PC’ens IP i Git Bash eller PowerShell:

```bash
ipconfig
```

Brug IPv4-adressen på Wi-Fi-adapteren, fx `192.168.1.42`. Windows Firewall skal tillade indgående TCP 8765 for `bike_sim`.

Valgfrit: fra samme maskine kan `python3 scripts/tcp_client.py` sende `data/aarhus.gpx` og udskrive live turdata.

## 3. Byg og installer APK på Galaxy S24

I Android Studio: åbn mappen `android`, vent på Gradle-sync, og kør `app` på telefonen.

Eller i PowerShell:

```powershell
$env:JAVA_HOME = "C:\Program Files\Android\Android Studio\jbr"
cd android
.\gradlew.bat :app:assembleDebug
adb install -r app\build\outputs\apk\debug\app-debug.apk
```

På telefonen: Indstillinger → Om telefonen → tryk på build-nummer, og slå USB-fejlfinding til, hvis du installerer med `adb`.

## 4. Forbind telefon og simulator

1. Lad simulatoren køre.
2. Åbn Wayfinder på S24.
3. Fanen **Forbind**: lad “Simulator via TCP” være slået til.
4. Skriv PC’ens IP og port `8765`.
5. Tryk **Forbind**. Status skal sige at TCP er forbundet.
6. Fanen **Tur** skal vise fart, distance og position, mens GPX-afspilningen kører.
7. Fanen **Indstil** kan sende datafelt-layout (2/4/6 felter) til computeren, når forbindelsen er åben.

Hvis forbindelsen fejler: telefon og PC skal være på samme net, IP’en skal være Wi-Fi-adressen, og firewallen skal tillade port 8765.

## 5. Planlæg en AI-rute og send den

1. Fanen **Indstil**: indsæt din LLM API-nøgle. Standard-URL er OpenAI-kompatibel (`https://api.openai.com/v1`). Andre udbydere virker, hvis de taler samme chat-API. Nøglen gemmes kun på telefonen.
2. Routing står som `brouter` og kræver ingen nøgle. `ors` og `graphhopper` kræver en nøgle i feltet under.
3. Gem.
4. Fanen **Plan**: skriv eller tryk **Tal** og sig fx  
   `100 km road loop from Aarhus C on cycle paths past nice sights`
5. Tryk **Planlæg**. Appen lader sprogmodellen lave waypoints og BRouter beregne en cykelrute. Ruten vises på kortet.
6. Tryk **Send rute til computer**.
7. Turskærmen viser kortet, den lyseblå rute og den gule pil. Det blå banner øverst på kortet viser svingpilen, afstanden og gaden, fx **OM 342 m Marselis Boulevard**. Kører afspilningen væk fra ruten, vises **UDEN FOR RUTE**.

Du kan også importere en GPX-fil på fanen **Rute** og sende den på samme måde. `data/aarhus.gpx` ligger i repoet og kan kopieres til telefonen.

## 6. Optag en tur og hent den

1. I simulatoren: tryk **REC**, kør et stykke, tryk **LAP**, **PAUSE** og **REC** igen for at stoppe.
2. Filen ligger i `rides/ride-<unix>.gpx`.
3. I appen, fanen **Tur**: tryk **Hent seneste tur**. GPX-filen gemmes i appens lager.
4. Samme GPX kan uploades til Garmin Connect eller Strava. Puls og kadence ligger som Garmin TrackPointExtension.

## Kort til andre områder

Skriptet henter **ikke** fliser fra `tile.openstreetmap.org`. OSM’s tile policy forbyder bulk-download og offline-prefetch derfra. I stedet hentes OSM-data og tegnes lokalt i en mørk, anti-aliaset stil med vand, parker og veje. Gadenavne lægges på opret, når kortet vises.

```bash
python3 -m pip install pillow
python3 scripts/make_tiles.py --preset aarhus --out tiles
python3 scripts/make_tiles.py --bbox 10.15,56.12,10.26,56.19 --zoom 13-15 --out tiles
python3 scripts/make_tiles.py --osm my-extract.osm --bbox 10.15,56.12,10.26,56.19 --out tiles
```

`--bbox` er vest,syd,øst,nord. Kopiér `tiles` til roden af microSD-kortet. Data © OpenStreetMap-bidragydere, ODbL.

Gadenavnet på svingbanneret kommer fra `data/roads.txt`:

```bash
python3 scripts/make_roads.py data/osm/aarhus.osm -o data/roads.txt --near data/aarhus.gpx
```

Kopiér `roads.txt` til roden af microSD. Uden filen viser banneret svingtypen i stedet for gaden.

En stor `.osm`-fil caches under `data/osm/` og skal ikke committes. Aarhus-fliserne i repoet er allerede tegnet.

## Firmware

Board: Waveshare ESP32-S3-Touch-LCD-2.8. GNSS: u-blox M10 på UART, TX GPIO43, RX GPIO44, 9600 baud, 3V3. Nogle M100 Mini-moduler leveres med 115200 og UBX. Så skal de sættes til NMEA 9600, før de virker med denne firmware.

```bash
docker run --rm -v "$PWD:/project" -w /project/firmware espressif/idf:release-v5.5 idf.py build
docker run --rm -v "$PWD:/project" -w /project/firmware --device /dev/ttyUSB0 espressif/idf:release-v5.5 idf.py -p /dev/ttyUSB0 flash monitor
```

På Windows bruges den port, enheden får i Enhedshåndtering. ESP-IDF skal være installeret, eller byg i WSL/Docker.

Læg `aarhus.vmap`, `roads.txt` og gerne `aarhus.gpx` på microSD. `tiles` er kun reserve, hvis vektorfilen mangler. `roads.txt` giver gadenavnet på svingbanneret. BLE vækkes med PWR-tasten. I Android-appen slås TCP fra, før du forbinder til `Wayfinder`.

Protokollen står i [docs/ble-protocol.md](docs/ble-protocol.md).

## Tests

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/bike_tests data/aarhus.gpx
cd android && ./gradlew :app:testDebugUnitTest
```

## Hvad der er stubbet eller kræver hardware

| Del | Status |
| --- | --- |
| Simulator, kort, navigation, GPX-optagelse, TCP | Virker på PC |
| Android TCP, GPX-import, AI-plan med nøgle, send rute, live data, hent tur | Bygget. Telefon + PC skal testes af dig |
| BLE til rigtig cykelcomputer | Implementeret i firmware og app, ikke kørt på radio her |
| Puls, kadence, effekt som BLE central | Firmware scanner, forbinder og abonnerer på 0x180D, 0x1816 og 0x1818. Skal prøves med rigtige sensorer |
| Display, touch CST328/CST3530, GNSS, SD, batteri | Pinout fra Waveshare-demo. Kræver boardet |
| FIT-filer | Optagelse er GPX, som Garmin Connect og Strava kan læse |
| Windows BLE-peripheral til simulatoren | Ikke lavet. Brug TCP |

Berøring på CST328 returnerer i den nuværende firmware altid et tryk, indtil den rigtige status-byte er tjekket på boardet. GNSS-uret bruges til GPX-tid, når modulet sender dato.

## English

Wayfinder is a DIY GPS bike computer for the Waveshare ESP32-S3-Touch-LCD-2.8 and an Android app. The firmware and the PC simulator share the same UI code.

Language can be switched on the computer under **Menu → Language** (Dansk / English) and in the app under **Settings → Language** (System / Dansk / English). The choice is saved and applies immediately. The app sends the language to the computer over BLE or TCP so the phone and computer match. Start the simulator with `--lang da` or `--lang en` to override the saved setting. The first run defaults to Danish. Units stay metric (`km/t` in Danish, `km/h` in English).
