Las herramientas GPL que TreeLevel no puede contener, en su máquina — nada sale de ella. TreeLevel funciona en un
sandbox y no lanza ningún programa; este paquete es lo que tiene permiso para ejecutarlas.

### Novedades de la 0.6.0

- **Los sucesos en el formato binario de TreeLevel (.tlev)** cuando TreeLevel 1.10 lo pide: Pythia 8 lo escribe
  directamente, y el motor convierte a este formato la salida de Herwig, Sherpa, WHIZARD y CalcHEP. Los mismos
  sucesos, cuatro veces más ligeros (pp → Z → μμ, 400 sucesos: 81 MB de texto HepMC, 20 MB en binario). El formato
  se describe en `Protocol/TLEV.md`.
- TreeLevel 1.3 a 1.9 no piden nada de esto y reciben el mismo texto HepMC que con la 0.5.0; mismos generadores,
  mismas versiones.

### Instalar

- Para Mac **Apple Silicon e Intel**, macOS 13 o posterior.
- Arrastrar `TreeLevel Tools.app` a `/Applications` y abrirla una vez.
- Cuatro generadores están **ya dentro**, nada más que instalar:
  - **Pythia 8** y **Herwig 7** visten los sucesos de TreeLevel entre dos leptones: cascada, hadronización,
    desintegraciones. **Pythia 8** controla también la fuente Máquina: dos haces, una energía, y todo lo que produce
    la colisión.
  - **Sherpa 3** y **CalcHEP 3** calculan por sí mismos el proceso descrito por el diagrama.
- TreeLevel los ofrece entonces en el espacio Generación.

Las tarjetas de todos los generadores las escribe el mismo motor C++ que dentro de la imagen Docker: un mismo trabajo
da la misma tarjeta en el Mac y en Linux.

**WHIZARD 3** no está incluido: compila cada proceso con gfortran, que ni macOS ni Xcode proporcionan. Dos maneras de
tenerlo, que se marcan en la ventana de TreeLevel Tools:

- la **imagen Docker** `ghcr.io/gpasa/treelevel-tools:latest`, que lleva las cinco herramientas; marcada, ejecuta
  **todos** los trabajos, y los generadores incluidos aquí callan;
- su **propia instalación** (MacPorts, Homebrew), si tiene una.

Ninguna de las dos se usa por defecto: de entrada solo se ofrecen los generadores incluidos aquí, para que un mismo
documento dé el mismo resultado en dos máquinas.

Firmado y notarizado por Apple. Sumas de control en `SHA256SUMS.txt`.
