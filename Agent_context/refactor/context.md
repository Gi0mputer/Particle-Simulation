# Refactor Particle-Simulation — Documento di context

> Creato: 2026-07-08. Fase: piano confermato, implementazione in corso.
> Branch: si lavora direttamente su `main` (scelta esplicita).
> Nota: progetto personale — questo Agent_context VA committato su GitHub.

## Obiettivo

Studio completo del programma e progettazione di un refactor che renda il codice
estensibile in vista delle idee future (`next-ideas.txt`: specie, forze a zone,
collision engine, mondo esteso).

## Cos'è il programma

Simulazione di particelle interamente su GPU (OpenGL 4.5 compute shaders):
fino a 5M particelle con tre motori combinabili — **Physarum** (slime mold),
**Boids** (flocking) e **collisioni** — più interazione mouse e post-processing.

### Pipeline per frame

1. **CPU** (`main.cpp`): UI ImGui → pusha ~40 parametri a `SimulationGPU` → timestep fisso 1/60
2. **GPU pass 0** (se boids/collisioni attivi): `grid_reset.comp` + `grid_build.comp`
   — spatial hashing con linked list atomica (GridHead SSBO + ParticleNext SSBO)
3. **GPU pass 1**: `update.comp` (639 righe) — sensing physarum, ricerca vicini
   su griglia, boids, collisioni, forze mouse, movimento, topologia bordi
   (toro/rimbalzo/Klein), deposito scia su texture
4. **GPU pass 2**: `blur.comp` — box blur 3×3 + fade + tone mapping + auto-dim
5. **Render**: `RenderPipeline` → quad fullscreen + `final.frag` (5 color mode)

### File e responsabilità attuali

| File | Righe | Ruolo |
|---|---|---|
| `src/main.cpp` | 1056 | entry point + stile ImGui + UI completa + preset save/load + wiring parametri + main loop |
| `src/SimulationGPU.cpp` (+`.h` 242) | 701 | risorse GPU, compile shader, griglia, update, profiling |
| `shaders/update.comp` | 639 | tutta la fisica |
| `src/RenderPipeline.cpp` | 112 | quad + pass finale |
| `src/Shader.cpp` | 102 | compile/link vert+frag (NON usato per i compute) |
| `src/Utils.cpp` | 239 | timestep, FPS counter, risoluzioni, GLAD, hardware info |
| `src/windowmanager.cpp` | 107 | finestra GLFW, fullscreen |
| `src/InputHandler.cpp` | 26 | mouse |
| `src/GpuDiagnostics.cpp`, `GpuPreference.cpp` | 188 | enumerazione GPU via DXGI, export per GPU dedicata |

## Problemi trovati (in ordine di importanza)

### P1 — Duplicazione dei parametri (il problema centrale)

Ogni parametro di simulazione esiste in **6 posti** che vanno tenuti allineati a mano:

1. campo in `SimulationParams` (main.cpp:150)
2. clamp in `clampParams` (main.cpp:238)
3. riga in `saveParamsToFile` (main.cpp:285)
4. riga in `loadParamsFromFile` (main.cpp:344)
5. widget ImGui + chiamata al setter (main.cpp:966+)
6. membro `m_*` + getter/setter in `SimulationGPU.h` + upload uniform in `update()`

~40 parametri × 6 posti. Aggiungere un parametro oggi = toccare 6 file/sezioni.
Le divergenze esistono già:
- `inertia` clampata a 0.99 in main ma 0.999 nel setter
- commento in `SimulationGPU.h:81` dice boundary 0-3, il setter clampa 0-2
- `mouseOscFreq` clampata due volte di fila (main.cpp:278-279, copy-paste)

### P2 — main.cpp god-function

1056 righe in un'unica funzione: stile ImGui (90 righe), persistenza preset
(110 righe), UI (470 righe), wiring (60 righe), loop. Nulla è riusabile o
testabile separatamente.

### P3 — Compilazione shader duplicata

`createComputeShaders()` ripete 4 volte lo stesso blocco compile+link+check
(~20 righe l'uno). La classe `Shader` esiste ma gestisce solo vert+frag.
Serve un helper unico per compute program.

### P4 — Uniform location cercate per stringa ogni frame

`glGetUniformLocation` chiamata ~40 volte per update (più volte per step di
timestep!). Funziona, ma è lavoro ripetuto: le location non cambiano dopo il
link. Da cachare una volta.

### P5 — Bug veri

- **`glfwPollEvents` chiamato 2× per frame**: nel main loop (main.cpp:435) E
  dentro `WindowManager::swapBuffers()` (windowmanager.cpp:67)
- **Fullscreen→window perde le dimensioni**: `framebufferSizeCallback`
  sovrascrive `windowedWidth/Height` con le dimensioni fullscreen, quindi il
  ripristino usa quelle sbagliate
- **`WindowManager::handleInput()` (F12 fullscreen) mai chiamato** — feature morta
- **`FPSCounter` istanziato ma mai aggiornato** — codice morto
- **`TimestepManager` senza cap**: se un frame è lento, accumula step extra che
  rallentano il frame dopo → rischio "spiral of death" (freeze progressivo)
- **Collisioni fisicamente rotte** (già noto, next-ideas #5: energia infinita).
  Nota: lo slider Restitution arriva a 1.5 e `p.speed = mix(p.speed, p.speed * uRestitution, 0.1)`
  con restitution > 1 aggiunge ~5% di velocità a ogni frame di contatto → crescita esponenziale
- **Collisioni "quantizzano" le posizioni** (segnalato dall'utente 2026-07-08).
  Ipotesi principale da verificare: i cap sulla ricerca vicini
  (MAX_GLOBAL_CHECKS=64, budgetPerCell fino a 1) fanno sì che ogni particella
  veda solo un piccolo campione di vicini, per lo più la testa della linked
  list di ogni cella → la repulsione agisce "per cella" invece che per coppia
  → le particelle si aggregano in grumi allineati alla griglia spaziale
  (passo = cellSize ≈ collisionRadius*0.8, clamp 10-80px) che appare come
  quantizzazione. Ipotesi secondaria: turnRate = clamp(avgOverlap*0.5, 0.1, 1.0)
  arriva a 1.0 con overlap ≥ 2px → l'angolo scatta istantaneamente alla
  direzione di fuga, azzerando la diversità angolare (banding).
  Piano di verifica: pausa + step singolo, alzare temporaneamente i cap,
  ridurre il numero di particelle, eventualmente visualizzare la griglia.
- `update.comp:623`: chiamata fake `hsv2rgb(vec3(0.0))` morta
- Include `"WindowManager.h"` ma il file è `windowmanager.h` — funziona solo su
  Windows (filesystem case-insensitive)

### P6 — Minori

- Timer query GPU riusate senza double-buffering (possibile mix tra frame)
- `rand()` C senza seed, pattern deprecato in C++ moderno
- Commenti misti italiano/inglese, commenti stale
- `resize()` chiamato ogni frame (early-return ok, ma fragile)
- Due percorsi diversi di seeding particelle (`setActiveParticleCount` random
  sparse vs `resetParticlePositions` esplosione dal centro)

## Piano di refactor proposto (step a effort costante)

Ogni step lascia il programma compilabile e funzionante.

- [x] **Step 0 — Baseline** (2026-07-08): build OK (VS2022, CMake in C:\tools,
      deps vcpkg pre-installate nel repo), run OK su NVIDIA RTX A1000 6GB.
      Smoke test: avvio, caricamento preset e init griglia funzionanti.
- [x] **Step 1 — Tabella parametri** (2026-07-08): creati
      `include/SimulationParams.h` + `src/SimulationParams.cpp`.
      Struct + tabella di descrittori con puntatori a membro
      (`std::variant<float P::*, int P::*, bool P::*, float (P::*)[3]>`);
      clamp/save/load sono loop sulla tabella, vincoli incrociati
      (speedMin/Max, colorSpeedMin/Max) in coda a `clampParams`.
      Nomi chiave .cfg invariati → preset esistenti compatibili.
      main.cpp: rimosse struct + 3 lambda (~220 righe). Build + smoke test OK.
      Restano i "posti" 5-6 della duplicazione (widget UI e setter/uniform
      SimulationGPU) → Step 2 e 3.
- [x] **Step 2 — Estrarre la UI** (2026-07-08): creati `Ui.h/.cpp` (context
      ImGui, stile, toolbar, menu completo) e `PresetManager.h/.cpp` (stessi
      messaggi di stato di prima). main.cpp → ~190 righe di orchestrazione.
      NOVITÀ: toolbar play/pausa/step sempre visibile in alto a sinistra,
      tasto P per pausa, F11 per fullscreen. In pausa l'accumulatore del
      timestep si svuota comunque (niente recupero step alla ripresa); "step"
      esegue un singolo update — pensato per debuggare la quantizzazione
      collisioni. Fix inclusi: doppio glfwPollEvents rimosso da
      swapBuffers; FPSCounter morto rimosso dal main. Build + smoke test OK.
- [x] **Step 3 — `ComputeProgram` helper + cache uniform** (2026-07-08):
      creati `ComputeProgram.h/.cpp` (load con #define iniettati, errori col
      path, cache uniform location). SimulationGPU usa 4 istanze; le ~40
      glGetUniformLocation per step ora sono cache hit. Fix collaterale:
      resize() leakava i program della griglia (ricreati senza delete).
- [x] **Step 4 — Bug fix** (2026-07-08):
      - Ripristino da fullscreen: WindowManager ora separa currentWidth/Height
        (dal callback) da windowedWidth/Height (salvate solo entrando in
        fullscreen); handleInput (F12 morto) rimosso
      - Cap anti spiral-of-death nel TimestepManager (max 5 step di backlog)
      - windowmanager.h/.cpp → WindowManager.h/.cpp (git mv, case degli include)
      - Shader: rimossa fake call hsv2rgb e commenti duplicati
      - **Query GPU double-buffered**: il profiling NON aveva mai stampato
        nulla — le query venivano lette nello stesso frame in cui erano
        emesse (mai available) e sovrascritte al frame dopo. Ora due set in
        alternanza: si scrive il set corrente, si legge quello del frame
        precedente. La riga di log include il numero di particelle attive.
      - Extra: `Avvia.bat` (launcher cliccabile), preset da CLI
        (`ParticleSimulation.exe <nomePreset>`), `configs/benchmark.cfg`
- [ ] **Step 5 — baseline PENDENTE**: il benchmark da 30s è stato interrotto
      due volte (finestre chiuse durante l'uso del PC da parte dell'utente).
      Da rifare a macchina libera: `ParticleSimulation.exe benchmark` per 30s,
      raccogliere le righe `[GPU] Particles: ...` e registrare qui le medie
      PRIMA di qualsiasi ottimizzazione.
- [ ] **Step 5 — Campagna di ottimizzazione** (vedi direzione futura #7):
      benchmark baseline → griglia ordinata (sort+prefix sum, fixa anche la
      quantizzazione collisioni) → particella 16B → velocity vec2 → blur
      shared memory. Un cambio alla volta, sempre misurato contro la baseline.
- [ ] **Step 6 (futuro, opzionale)**: split di `SimulationGPU` in componenti
      (SpatialGrid, TrailMap), pulizia update.comp, collision engine dedicato
      (prerequisito per next-ideas #4-5), screensaver director, redesign UI
      completo, portabilità WebGPU

## Revisione critica del design della simulazione (2026-07-08)

Su richiesta dell'utente: il comportamento attuale NON è una specifica da
preservare — valutazione critica di cosa tenere, rivedere, mettere in dubbio.

### Bug oggettivi (non opinioni)

- **[FIXATO 2026-07-08] Rumore congelato**: il seed in update.comp era
  `idx * 1664525u + uint(uDt*10000)`; con timestep fisso uDt è costante →
  randomSteer era una COSTANTE per particella, per sempre. Il "random
  steering" del physarum era in realtà un bias fisso alla nascita.
  Fix: uniform `uFrame` (contatore step) mescolato nel seed; applicato anche
  al seed dell'offset di visita dei vicini (il campionamento cappato diventa
  dither temporale invece di bias sistematico). I pattern potrebbero cambiare
  visibilmente — atteso e voluto.

### Da rivedere (difetti di design)

- **R2 — Presentazione dentro il loop di simulazione**: blur.comp applica
  tone mapping log + auto-dim e SCRIVE il risultato nella trail map che è lo
  stato della simulazione (feedback loop + input del sensing physarum). Ogni
  frame lo stato viene ricompresso; il sensing legge valori tone-mappati.
  **DECISIONE UTENTE (2026-07-08): era intenzionale** — esplorazione di
  "cosa succede se influenzo la simulazione con filtri/colori/convoluzioni
  nel feedback". Direzione concordata: promuovere il concetto a modulo
  esplicito "trail effects" — catena di trasformazioni della trail map
  attivabili singolarmente (tone-feedback on/off, hue rotation → qui vive il
  mutation offset, convoluzioni custom), mentre final.frag ha SEMPRE un tone
  mapping pulito solo-display. Non si rimuove il giocattolo: lo si rende uno
  strumento controllabile. I preset andranno ritarati quando si attiva.
- **R3 — Rappresentazione angle+speed vs velocity vec2**: il modello a
  angolo+velocità è naturale per il physarum (steering) ma innaturale per
  boids/mouse/collisioni (forze vettoriali convertite in angoli via atan, poi
  blend di direzioni normalizzate). Passare a velocity vec2 + forze (modello
  Reynolds classico): boids/mouse/collisioni diventano somme di forze,
  physarum una rotazione della velocità. Bonus: via gran parte di
  cos/sin/atan (ottimizzazione #7). Le magnitudini delle forze boids oggi
  vengono buttate via (tutto normalizzato → i pesi contano solo in rapporto
  tra loro, steer fisso 0.1): col modello a forze tornano significative.
- **R4 — Collisioni: tre metafore mescolate**: push posizionale + steering
  angolare + damping "restitution" che non è restituzione (con valori >1 è
  una pompa di energia: causa del bug energia infinita; slider arriva a 1.5).
  Decidere cosa devono essere: (a) separazione di folla (semplice, scala a
  1M) o (b) urti fisici impulso-based (richiede R3). Proposta: (a), rinominata,
  finché non c'è R3.
- **R5 — Due controller di velocità in conflitto**: il boost di densità
  physarum (`mix(p.speed, targetSpeed, 0.1)`) e il blend inerzia
  (`mix(p.speed, desiredSpeed, 1-inertia)`) tirano p.speed in direzioni
  diverse nello stesso frame. Serve un solo "proprietario" della velocità.
- **R6 — Trail deposit**: scrittura non-atomica (depositi persi, race) e
  saturazione a 1.0 rapida in zone dense → la trail map diventa binaria e il
  gradiente che il physarum annusa sparisce → il comportamento cambia
  qualitativamente col numero di particelle. Opzione: trail in float
  (R16F/RGBA16F) con range HDR, tone mapping solo a display (si sposa con R2).
  **DECISIONE UTENTE (2026-07-08)**: 8-bit resta come OPZIONE (velocità
  massima + estetica "quantizzata"); float si aggiunge come formato
  selezionabile nel combo esistente. Idea laterale registrata: overflow-wrap
  deliberato nel deposito (oggi il codice SATURA con min(), non overflowa —
  per l'effetto voluto servirebbe un wrap esplicito tipo fract come trail
  effect; il color mode "Psycho Overflow" già lo simula a display).
  **R3 modello a forze: APPROVATO dall'utente.**

### Da mettere in discussione (valore vs complessità)

- **Specie**: mezzo-implementate (varianti sensing + hue shift) ma tutte le
  specie annusano la stessa scia (luminanza). O si sviluppano (sensing
  per-canale → next-ideas #3) o si tolgono. Proposta: tenere, sono la base
  giusta per next-ideas #3.
- **Stack luminosità**: toneExposure + autoDimThreshold/Strength + Global =
  4 slider sovrapposti che si combattono (concausa della UI "macchinosa").
  Collassare in 1-2 controlli percettivi quando si fa R2.
- **Klein bottle**: complica ogni percorso bordi/vicini e topologyAwareDiff
  valuta solo 3 alternative (approssimazione). MA è distintiva e divertente →
  tenere così com'è.
- **Mutation offset (chameleon)**: esperimento dichiarato dall'utente
  (next-ideas #1) — tenere come esperimento, rivalutare dopo R2.
- **Color mode di final.frag "senza senso" (feedback utente 2026-07-08)**:
  concordato che vanno rivisti. Analisi: i 5 modi (Standard, Legacy Supernova,
  Neon Thermal, Bismuth, Psycho) sono ad-hoc, tutti pilotati dalla sola
  densità (canale R) con scale magiche (×255, ×50, ×5...), buttano via il
  colore RGB che la trail map già contiene, e leggono una densità già
  tone-mappata nel loop (interazione con R2). neonSpeed/neonRange cambiano
  significato da modo a modo. Direzione proposta: sostituirli con un sistema
  di grading unico (densità → gradiente/palette editabile + modulazione
  animata opzionale), da progettare INSIEME alla separazione
  simulazione/display (R2) e al modulo trail-effects. Legacy Supernova può
  sopravvivere come preset di palette (valore nostalgico, deriva da
  Fire Ball 2.0).

## Esperienza vissuta / note

- Il progetto ha una storia: deriva da "Fire Ball 2.0" (progetto C legacy in
  `particle old project example/`), il color mode "Legacy Supernova" lo emula.
- `BOIDS_DESIGN.md` descrive un design con sort+prefix-sum ma l'implementazione
  reale usa linked list atomica (più semplice, va bene fino a ~4M particelle
  secondo DEV_REPORT).
- I limiti hard nello shader (MAX_GLOBAL_CHECKS=64, MAX_CELL_CHECKS=8) esistono
  per prevenire crash TDR del driver — NON rimuoverli.
- La logica specie esiste già in embrione (`species` 0/1/2, hue shift + varianti
  sensing physarum in update.comp) — rilevante per next-ideas #3.

## Direzioni future richieste dall'utente (2026-07-08)

1. **Portabilità (web + mobile)** — vincolo tecnico chiave: il core è OpenGL 4.5
   compute shader. WebGL2 NON ha compute shader → una versione web richiede
   WebGPU (WGSL) o riscrittura della simulazione come ping-pong di fragment
   shader. iOS non ha OpenGL moderno (solo Metal). La via realistica
   cross-platform è WebGPU: gira nei browser moderni e su nativo via Dawn/wgpu.
   Impatto sul refactor: separare "core di simulazione" (parametri, logica,
   orchestrazione) dal backend grafico rende qualsiasi port futuro possibile.
2. **UI rivista** — ImGui è una dev-UI; una UI "prodotto" andrebbe ripensata,
   e su web andrebbe comunque rifatta (HTML/CSS). L'estrazione della UI dal
   main (Step 2) è il prerequisito.
   Feedback utente 2026-07-08: la UI attuale è "piena di parametri, macchinosa
   e difficile da usare". Proposta a due livelli:
   - **Livello base**: toolbar minimale sempre visibile (play/pausa/step,
     preset selector, motori on/off) + pochi macro-slider ad alto impatto
   - **Livello advanced**: pannello completo auto-generato dalla tabella
     parametri dello Step 1 (raggruppamento, min/max e widget derivati dai
     descrittori — gratis una volta fatta la tabella)
   - **Macro-parametri**: uno slider "creativo" che pilota più parametri
     low-level insieme (es. "Energia" → speed + trailFade + toneExposure)
3. **Pausa** (richiesta utente 2026-07-08) — tasto P + bottone UI. Con il
   timestep fisso è banale: se in pausa si salta `simulation.update()` ma si
   continua a renderizzare. Aggiungere anche "step singolo" (avanza di un
   frame): quasi gratis e prezioso per debuggare il bug di quantizzazione
   delle collisioni.
4. **Modalità screensaver** — un "director" che interpola tra preset nel tempo
   (curve di parametri, transizioni). Effort basso, si appoggia alla tabella
   parametri dello Step 1 (interpolare = loop sulla tabella). Fit ottimo.
5. **Minigame con agenti** — predatori/agenti speciali (già in TODO di
   DEV_REPORT). Effort medio, richiede input handling migliore e game state.
6. **Estensione 3D** — riscrittura sostanziale: griglia 3D, trail map come
   texture 3D (memoria: 4K 2D RGBA8 = 33MB, un volume 512³ = 512MB), camera,
   rendering volumetrico o point sprite. È un progetto a sé, non uno step.
7. **Ottimizzazione spinta** (richiesta utente 2026-07-08) — portare la
   simulazione al massimo dell'efficienza. Opportunità individuate nello
   studio, in ordine di impatto atteso:
   - **Griglia ordinata al posto della linked list atomica** (counting sort +
     prefix sum su GPU, già indicata come TODO in DEV_REPORT). La linked list
     ha due costi: contesa su `atomicExchange` in celle dense e "pointer
     chasing" (ogni vicino è un accesso a memoria casuale, zero coalescing).
     Con la griglia ordinata i vicini di una cella sono contigui in memoria →
     letture coalesced, niente atomiche in lettura, e si possono alzare/
     eliminare i cap MAX_GLOBAL_CHECKS/budgetPerCell. SINERGIA: è la stessa
     modifica che dovrebbe eliminare il bug di quantizzazione delle collisioni.
   - **Particella a 16 byte invece di 32**: `GpuParticle` ha 12 byte di
     padding inutile (vec2+float+float = 16B è già std430-friendly). Dimezza
     il traffico di memoria sul buffer particelle (a 5M: 320MB → 160MB).
   - **Velocità come vec2 invece di angle+speed**: oggi ogni frame fa
     atan/cos/sin più volte per particella solo per convertire
     rappresentazioni. Con velocity vec2 le trascendenti servono quasi solo
     al sensing physarum. Riduce ALU e semplifica inertia/bounce.
   - **Blur con shared memory** (tile caricato una volta per workgroup invece
     di 9 imageLoad per pixel) e/o blur separabile.
   - **Deposit non-atomico è anche un bug**: `imageLoad+imageStore` in
     update.comp è una race tra particelle sullo stesso pixel (depositi
     persi). Valutare atomic su r32ui o accettarlo documentandolo.
   - **UBO per gli uniform + varianti shader** (#define per feature attive
     invece di branch uniformi) — minori.
   - **Metodo**: PRIMA la baseline. Preset benchmark riproducibile (seed
     fisso, N particelle, feature attive), log per-pass dei timer GPU già
     esistenti, confronto prima/dopo per ogni modifica. Mai ottimizzare
     senza misura.

## Decisioni pendenti

- Nome branch per il refactor: da decidere con l'utente
- **Direzione strategica**: quale tra le 5 direzioni sopra guida le priorità
  (la portabilità cambierebbe il refactor più di tutte)
- Scelta tecnica Step 1 da validare: descrittori con puntatori a membro vs
  macro vs map — proposta: array di descrittori, la più leggibile
