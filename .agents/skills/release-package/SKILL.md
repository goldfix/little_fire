---
name: release-package
description: Prepara il pacchetto di rilascio di little_fire per la piattaforma corrente (zip Windows o macOS, nome con versione e piattaforma). Compila in Release, esegue i test a scelta, controlla l'eseguibile e copia lo zip in tmp/release. Usala solo quando l'utente chiede una release o un pacchetto.
---

# Release package

Prepara lo zip di rilascio di `little_fire` su Windows o su macOS. Il lavoro è tutto in uno script Python (`scripts/make_release.py`, sola libreria standard) che l'utente può lanciare a mano.

## Quando usarla

Solo su richiesta esplicita di una release o di un pacchetto. Non fa commit, non crea tag e non fa push (AGENTS.md, regola 5): il tag `v<versione>` lo mette l'utente.

## Input da chiedere all'utente

1. **Versione** `MAJOR.MINOR.PATCH` (ad esempio `0.2.0`). Deve coincidere con `project(little_fire VERSION ...)` in `CMakeLists.txt`. Se non coincide, lo script si ferma: prima si aggiorna `CMakeLists.txt` (con l'accordo dell'utente), poi si lancia.
2. **Test sì o no.** Di default lo script esegue i test (CTest). Con `--skip-tests` li salta.

## Come si lancia

Dalla radice del repository:

```bash
# Windows (Git Bash): prima l'ambiente MSVC
source py_env.sh active
python -B .agents/skills/release-package/scripts/make_release.py 0.2.0

# macOS
python -B .agents/skills/release-package/scripts/make_release.py 0.2.0

# senza test
python -B .agents/skills/release-package/scripts/make_release.py 0.2.0 --skip-tests
```

Lo script va usato con `python -B` (AGENTS.md, regola 13). Prima di lanciarlo chiudere `little_fire.exe` su Windows (LNK1168).

## Cosa fa lo script (in ordine)

1. Controlla la versione (formato e coincidenza con `CMakeLists.txt`) e gli strumenti: `cmake`, `ninja`; su Windows `cl`; su macOS `make` e `otool`.
2. Avvisa se il repository ha file modificati (il pacchetto li include).
3. Configura e compila `build/` in **Release** (`-DCMAKE_BUILD_TYPE=Release`).
4. Esegue i test con CTest, salvo `--skip-tests`. Un test fallito ferma la release.
5. Controlla l'eseguibile: `--help` esce con codice 0. Su macOS controlla con `otool -L` che siano collegate solo librerie di sistema (`/usr/lib`, `/System`).
6. Crea lo zip in `build/package/` con una cartella interna `little_fire-<versione>-<piattaforma>-<arch>/`, che contiene l'eseguibile e `LICENSE`.
7. Copia lo zip in **`tmp/release/`** e stampa dimensione e SHA-256.

Nomi prodotti:

| Piattaforma | Zip |
| :--- | :--- |
| Windows x64 | `little_fire-<versione>-windows-x64.zip` |
| macOS Apple Silicon | `little_fire-<versione>-macos-arm64.zip` |
| macOS Intel | `little_fire-<versione>-macos-x86_64.zip` |

Ogni piattaforma produce il **proprio** zip: Windows solo su Windows, macOS solo su macOS. Il pacchetto Windows e quello macOS vanno preparati ciascuno sulla propria macchina.

## Regole e limiti

- **Build dir:** `build/` resta in Release dopo lo script. Per tornare al Debug di sviluppo: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug`, poi build normale.
- **Linux:** non supportato dallo script (le release sono solo Windows e macOS).
- **Contenuto del pacchetto:** l'eseguibile e `LICENSE`. Per aggiungere file, modifica `DOC_FILES` in `scripts/make_release.py`. Il README non è incluso: si scrive solo su richiesta (AGENTS.md, regola 15).
- **`tmp/release/`** è ignorata da git (`tmp/`): gli zip non vengono versionati.
- **Verifica nella console:** lo script non sostituisce il controllo visivo. Prima di una release, l'utente verifica il gioco nella console reale (regola 19).

## Dopo lo script

Riferire all'utente: nome dello zip, SHA-256, esito dei test (eseguiti o saltati), percorso in `tmp/release/`. Poi l'utente committa, mette il tag e carica la release.
