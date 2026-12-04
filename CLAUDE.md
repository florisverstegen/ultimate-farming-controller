# Ultimate Farming Controller

DIY game controller / button box voor Farming Simulator 25. Doel: ~80+ knoppen,
een aantal rotary encoders en 4 analoge assen, modulair opgebouwd uit losse
paneeltjes die met stekkers aan de hoofdunit hangen.

## Hardware

- **Microcontroller:** Raspberry Pi Pico 2 (RP2350), env `pico2` (standaard); Pico (RP2040) via env `pico`
- **Knoppen:** keten van 74HC165-schuifregisters (parallel-in, serial-out)
  - Huidige testopstelling: 2 kant-en-klare 74HC165-borden in keten, elk 24 ingangen (3 chips)
    (AliExpress item 1005013430566527, variant A). Pull-ups (10k) en ontkoppel-C op het bord.
  - Bord heeft 6 PH2.0-connectoren voor knoppen (elk 4 ingangen + GND) en twee
    5-polige PH2.0-ketenconnectoren:
    - **OUT** (GND, SCK, CS, 5V, MISO): gaat richting de Pico
    - **IN** (GND, Clock, Latch, 5V, Data): voor het volgende bord in de keten
  - Eindsituatie: 1 bord per module, doorgelust met 5-polige PH2.0-kabels
  - Eerdere zelfbouw met 2 losse DIP-chips had een bedradingsfout op de latchlijn (niet opgelost)
  - Knoppen schakelen naar GND, 10k pull-up naar 3,3 V -> ingedrukt = LOW
- **Analoge assen (later):** ADS1115 (16-bit, I2C) met B10K-potmeters
- **Encoders (later):** EC11, A/B rechtstreeks op Pico-GPIO (uitlezen via PIO),
  drukknop via schuifregister
- **Verlichting:** knoppen met 12 V-led, apart 12 V-circuit met ledstripdimmer.
  Staat los van de Pico; 12 V mag NOOIT op een Pico- of schuifregisterpin komen.

### Belangrijk

- Alles op de logicakant draait op **3,3 V** (Pico 3V3-pin). De Pico is niet 5 V-tolerant.
- De 74HC165-borden labelen hun voedingspin als "5V": daar gaat 3,3 V op.

## Pinverdeling

| Pico pin | Functie | Bord-connector OUT | 74HC165 pin |
|---|---|---|---|
| GP2 | LOAD (SH/LD) | CS | 1, alle chips |
| GP3 | CLOCK (CLK) | SCK | 2, alle chips |
| GP4 | DATA (QH van chip 1) | MISO | 9 van chip 1 |
| 3V3 | voeding | "5V" (krijgt 3,3 V!) | 16 |
| GND | massa | GND | 8, en 15 (CLK INH) |

Ketenvolgorde: chip 1 QH -> Pico, chip 1 SER (pin 10) <- chip 2 QH, laatste chip SER -> GND.

Borden in keten: bord 1 OUT -> Pico, bord 1 IN -> bord 2 OUT (5-polige PH2.0-kabel, 1-op-1).
Aantal borden instellen met `NUM_BOARDS` in `src/main.cpp`.

Bitvolgorde in de code: bord 1 (dichtst bij de Pico) eerst, per chip 8 bits (H..A).
Globaal bitnummer = (bord - 1) * 24 + bit op het bord.
Welke bordingang (1-24) bij welk bitnummer hoort, wordt in de monitor vastgesteld.

Gepland (nog niet aangesloten): 4 moduslampjes via ULN2803A op GP10-GP13 (PWM).

## Commando's

```bash
pio run                    # compileren (standaard: Pico 2)
pio run -e pico            # compileren voor Pico (RP2040)
pio run -t upload          # compileren + uploaden
pio device monitor         # seriele monitor (115200 baud)
pio run -t upload && pio device monitor   # alles in een keer
```

Eerste upload: BOOTSEL ingedrukt houden tijdens het aansluiten van de Pico.

Ontwikkel-pc: Windows (de werklaptop blokkeert USB-opslag). Seriele poort is meestal COM3.

## Debughulp in de firmware

- Onboard led knippert 1x per seconde zolang het programma draait.
- Kop + huidige stand worden geprint zodra de seriele monitor verbindt (ook na reset).
- Commando's in de monitor: `h` help, `s` status, `r` herstart, `b` herstart naar uploadmodus.
- Resetknop (optioneel) tussen Pico pin 30 (RUN) en GND.

## Werkwijze / afspraken

- Stapsgewijs bouwen, elke stap eerst valideren via de seriele monitor.
- Commit per werkende stap.
- Roadmap:
  1. [ ] Schuifregisterketen uitlezen en printen (huidige stap, `src/main.cpp`)
  2. [ ] Encoders via PIO
  3. [ ] ADS1115 + potmeters
  4. [ ] USB HID: meerdere virtuele gamecontrollers (max ~32 knoppen per stuk
     i.v.m. games die niet meer lezen), via Adafruit TinyUSB
  5. [ ] Configuratie: mapping van fysieke ingangen naar knopnummers per module
- Code-commentaar mag Nederlands of Engels; houd het consistent per bestand.
