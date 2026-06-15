# SDRPlayIntf

Interfaccia hardware per **CW Skimmer Server** (SkimSrv, di VE3NEA/Afreet) che
permette di usare ricevitori **SDRplay RSP2 / RSPduo** come sorgente IQ.

La DLL (`SDRPlayIntf.dll`) implementa le 6 funzioni canoniche dell'interfaccia
SkimSrv (`GetSdrInfo`, `StartRx`, `StopRx`, `SetRxFrequency`, `SetCtrlBits`,
`ReadPort`) con calling convention `__stdcall`, e fornisce a SkimSrv blocchi IQ
acquisiti dall'hardware SDRplay tramite l'API v3.x.

## Caratteristiche

- Acquisizione IQ dall'API SDRplay v3.x (caricata dinamicamente a runtime)
- Conversione campioni e assemblaggio in blocchi `BlockSize = SampleRate / 93.75`
- Supporto multi-ricevitore virtuale con rotazione di frequenza a timer
- Configurazione hardware via file INI (`SDRPlayIntf.ini`)
- Logging diagnostico opzionale (`SDRPlayIntf.log`)
- Supporta sample rate 48 kHz, 96 kHz, 192 kHz

## Prerequisiti

- **Windows 10/11**
- **Visual Studio 2022** (workload "Sviluppo di applicazioni desktop con C++")
- **SDRplay API v3.x** installata (https://www.sdrplay.com/api/)
  - Header: `C:\Program Files\SDRplay\API\inc`
  - La DLL `sdrplay_api.dll` viene caricata a runtime dal servizio SDRplay
- **CW Skimmer Server** (a 32 bit)

## Build

> **Importante:** SkimSrv è un'applicazione a **32 bit**, quindi la DLL va
> compilata per la piattaforma **Win32**.

### Da Visual Studio

1. Apri `SDRPlayIntf.sln`
2. Seleziona la configurazione **Release | Win32**
3. Compila la soluzione (`Ctrl+Shift+B`)
4. Output: `bin\Win32\Release\SDRPlayIntf.dll`

### Da Developer Command Prompt

```cmd
msbuild SDRPlayIntf.sln /p:Configuration=Release /p:Platform=Win32
```

## Installazione

1. Copia `SDRPlayIntf.dll` nella cartella di SkimSrv (es.
   `C:\Program Files (x86)\Afreet\SkimSrv\`)
2. (Opzionale) Crea `SDRPlayIntf.ini` nella stessa cartella per configurare
   l'hardware
3. Assicurati che il **servizio SDRplay API** sia in esecuzione
4. Avvia SkimSrv

## Configurazione (`SDRPlayIntf.ini`)

```ini
[SDRPlay]
GainReduction=40         ; Riduzione di guadagno in dB (20-59)
LNAstate=4               ; Stato LNA (0-8)
Antenna=Antenna_A        ; Antenna_A, Antenna_B, Hi_Z
RotationInterval=2       ; Intervallo rotazione frequenza in MINUTI
RSPSerial=               ; Seriale del device (vuoto = primo disponibile)
HIZ=0                    ; 1 per abilitare la porta Hi-Z
Debug=1                  ; 1 per abilitare il log diagnostico
```

Se il file non esiste, vengono usati i valori di default.

## Struttura del progetto

```
SDRPlayIntf.sln                       # Solution (solo progetto DLL)
SDRPlayIntf/
├── SDRPlayIntf.vcxproj               # Progetto DLL (Win32/x64, v143, C++17)
├── SDRPlayIntf.def                   # Esportazione delle 6 funzioni __stdcall
├── SDRPlayIntf.cpp                   # DllMain + funzioni esportate
├── skimsrv_types.h                   # Tipi interfaccia SkimSrv + stato interno
├── ini_config.h/.cpp                 # Lettura configurazione INI
├── rsp_device.h/.cpp                 # Enumerazione/selezione/configurazione device
├── streaming_engine.h/.cpp           # Acquisizione e assemblaggio blocchi IQ
├── freq_rotator.h/.cpp               # Rotazione frequenza multi-ricevitore
├── debug_log.h/.cpp                  # Logger diagnostico
├── sdrplay_api_real_impl.cpp         # Caricamento dinamico dell'API SDRplay
├── sdrplay_sdk_bridge.h/.cpp         # Bridge isolato verso l'SDK reale
├── isdrplay_api.h                    # Interfaccia DI per l'API SDRplay
├── sdrplay_api_types.h               # Tipi SDRplay (layout compatibile SDK)
└── sdrplay_api_real.h                # Dichiarazione implementazione reale
```

## Note

Il design dell'interfaccia e la sequenza di configurazione hardware prendono
spunto dal progetto [HermesIntf/SDRPlayIntf di JR8PPG](https://github.com/jr8ppg).
