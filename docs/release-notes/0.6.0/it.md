Gli strumenti GPL che TreeLevel non può contenere, sulla vostra macchina — nulla ne esce. TreeLevel è in sandbox e
non lancia alcun programma; questo pacchetto è ciò che ha il diritto di eseguirli.

### Novità della 0.6.0

- **Gli eventi nel formato binario di TreeLevel (.tlev)** quando TreeLevel 1.10 lo chiede: Pythia 8 lo scrive
  direttamente, e il motore vi converte l'output di Herwig, Sherpa, WHIZARD e CalcHEP. Gli stessi eventi, quattro
  volte più leggeri (pp → Z → μμ, 400 eventi: 81 MB di testo HepMC, 20 MB in binario). Il formato è descritto in
  `Protocol/TLEV.md`.
- TreeLevel dalla 1.3 alla 1.9 non chiede nulla di tutto ciò e riceve lo stesso testo HepMC che con la 0.5.0; stessi
  generatori, stesse versioni.

### Installare

- Per Mac **Apple Silicon e Intel**, macOS 13 o successivo.
- Trascinare `TreeLevel Tools.app` in `/Applications` e avviarla una volta.
- Quattro generatori sono **già dentro**, nient'altro da installare:
  - **Pythia 8** e **Herwig 7** vestono gli eventi di TreeLevel tra due leptoni: sciame, adronizzazione,
    decadimenti. **Pythia 8** pilota anche la sorgente Macchina: due fasci, un'energia, e tutto ciò che la
    collisione produce.
  - **Sherpa 3** e **CalcHEP 3** calcolano da sé il processo descritto dal diagramma.
- TreeLevel li propone allora nello spazio Generazione.

Le schede di tutti i generatori sono scritte dallo stesso motore C++ che all'interno dell'immagine Docker: uno stesso
lavoro dà la stessa scheda sul Mac e sotto Linux.

**WHIZARD 3** non è incluso: compila ogni processo con gfortran, che né macOS né Xcode forniscono. Due modi per
averlo, da spuntare nella finestra di TreeLevel Tools:

- l'**immagine Docker** `ghcr.io/gpasa/treelevel-tools:latest`, che porta i cinque strumenti; spuntata, conduce
  **tutti** i lavori, e i generatori forniti qui tacciono;
- la vostra **installazione personale** (MacPorts, Homebrew), se ne avete una.

Nessuna delle due è usata di default: in partenza sono proposti solo i generatori forniti qui, perché uno stesso
documento dia lo stesso risultato su due macchine.

Firmato e notarizzato da Apple. Somme di controllo in `SHA256SUMS.txt`.
