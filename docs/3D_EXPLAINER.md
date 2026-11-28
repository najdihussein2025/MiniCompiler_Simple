# The 3D narrated explainer (Automata Lab)

An extra view of the **Automata Lab** page. The lab already replays the three algorithms of
Chapter 2 step by step:

| Stage | Algorithm | Result |
|---|---|---|
| NFA · Thompson | regular expression → ε-NFA | `RegexToNfa.cpp` |
| DFA · Subset construction | ε-NFA → DFA | `NfaToDfa.cpp` |
| Minimal DFA · Moore | DFA → minimal DFA | `DfaMinimizer.cpp` |

The explainer draws the same steps as a 3D scene (Qt Quick 3D inside a `QQuickWidget`, no
WebEngine), animates what each step does, and narrates it with one or two sentences that are
shown as a subtitle and, if wanted, read aloud. A word test is replayed the same way. The
algorithms themselves were not changed.

## How to use it

### The 2D / 3D toggle

The stage row of the Automata Lab has a **2D / 3D** toggle. 2D is the old drawing; 3D is the
explainer scene. When the 3D view cannot be loaded (missing QML plugins, no 3D support) the
page keeps the 2D view. In the 3D view you can drag to orbit the camera, use the wheel to zoom
and double-click to reset the camera. When idle, the camera drifts slowly.

### Replaying the steps

- **Play** switches to 3D, folds away the transition table so the scene gets the whole drawing
  area, and plays the steps one after the other. The camera zooms onto what each step is about
  (the "focus box" of the step). The next step starts only when the current step's animation
  **and** its narration are both finished, so the picture and the voice stay in sync.
- **Prev / Next** animate exactly one step.
- **Scrubbing the slider** jumps straight to how a step looks at its end, without animation and
  without narration. Only the current step is ever animated.

### What each algorithm looks like

- **Thompson**: every new machine flies in from depth, new arrows draw themselves along the
  tube, and the machines that an operator (concatenation, union, star, plus, optional) combines
  are shown as translucent boxes that snap together.
- **Subset construction**: the input NFA is drawn above the DFA being built. The NFA set of the
  current DFA state glows cyan; `move(T, a)` sends amber particles along the `a`-arrows; the
  ε-closure spreads cyan light along the ε-arrows in breadth-first order; then the set condenses
  (particles) into the DFA state, which pops in if it is new or flashes if it already existed.
- **Moore**: states are coloured and pushed apart in depth by group. Each refinement round shows
  the two witness states and their arrows on the distinguishing symbol (amber), then the groups
  split apart. At the end, equivalent states slide together and the merged state pops in.

### Testing a word

**Test a word** works as before, and in 3D it is replayed move by move:

- a glowing token travels the path along the arrows;
- a word strip at the top of the scene marks the characters already read, the current one, and
  the one that failed;
- **accepted**: a green pulse on the final state and the label "ACCEPTED";
- **rejected**: the token stops where the run got stuck (or in the non-accepting final state),
  turns red and fades; the failing character is red and the label says "REJECTED".

Example with `(a|b)*abb`: `aabb` is accepted and ends in D4; `aacc` gets stuck on the first `c`
in D1.

### Narration

Each step, each move of a word and the verdict get a sentence, shown as the subtitle at the
bottom of the 3D view and as a line starting with ▸ in the **Algorithm Steps** panel. Examples
(exact output for `(a|b)*abb`):

> From {q0, q2, q4, q6, q7, q8} reading 'b' we reach q3. The ε-closure adds q0, q2, q4, q5, q7
> and q8, giving {q0, q2, q3, q4, q5, q7, q8}, a new state D2.

> D0 and D2 behave the same on every input, so Moore merges them.

> After 'aabb' we end in D4, which is accepting, so the word is in the language.

> After 'aa' we are in D1. D1 has no transition on 'c', so the automaton gets stuck. 'c' isn't
> in the alphabet {a, b}.

> After 'aab' we end in D3, which is not accepting, so the word is rejected.

The **NARRATION** card in the side column has:

- **Voice** on/off. When the voice is off, playback waits a reading time for each sentence
  instead of waiting for the voice.
- a voice picker (the installed offline Windows voices) and the speech **rate**;
- the playback **speed**: 0.5×, 1× or 2×;
- **Cinematic mode** and **Settings** buttons.

### Cinematic mode

The **Cinematic mode** button puts the window in full screen and hides everything except the
3D view and its subtitle: the header, the regex input, the stage row, the table, the side panels
and the main window's tabs. Keys: **Esc** exits (everything comes back), **Space** plays /
pauses, **←** / **→** go to the previous / next step. (The 3D view stays in the main window: in
Qt 6.8, moving a QQuickWidget to another top-level window made the app hang.)

### Ask why (optional, needs Ollama)

The **ASK WHY** card lets you type a question about the current step or verdict. The question is
sent, together with the facts of the step and its template sentence, to a local Ollama server.

- Request: `POST <url>/api/chat` with model `qwen-automata` by default, `stream: false`,
  `think: false`, temperature 0.3. The system prompt says to use only the given facts, never to
  invent states, symbols or transitions, and to answer in at most 2 sentences.
- Any `<think>…</think>` block in the reply is removed.
- The request is asynchronous (`QNetworkAccessManager`) with a 20 s timeout. On **any** error
  (no server, timeout, unusable reply) the card silently shows the template sentence instead.
- The card is hidden when Ollama does not answer `GET <url>/api/tags` within 2 s.
- Answers that come from the model are marked **AI rephrased**.

### Settings

**Settings** (in the NARRATION card) opens a dialog with:

- Ollama on/off, its URL (default `http://localhost:11434`) and the model name;
- an optional Piper voice: the path of `piper.exe` and of an `.onnx` voice model. Piper is used
  only when both files exist; otherwise the Windows voices are used.

All explainer settings (voice, rate, speed, Ollama, Piper) are stored with
`QSettings("CompilerStudio", "Compiler Studio")`, group `explainer`. With the defaults and no
Ollama the app works fully, with no AI and no network.

## Colour language

| Colour | Meaning |
|---|---|
| dim white-blue | idle state or arrow |
| cyan | the current set of states, the ε-closure |
| amber | the symbol being read (move, distinguishing symbol in Moore) |
| scale + glow ("pop in") | a new state or arrow |
| green | accepting (and the "ACCEPTED" pulse) |
| red | dead / rejected (the stuck token, the failing character) |

## Architecture

```
RegexToNfa / NfaToDfa / DfaMinimizer        (algorithms, unchanged)
        │  AlgorithmStep + StepDetail        (the facts of each step)
        ▼
ExplanationBuilder                           (core, pure C++, unit-tested)
        │  1–2 sentences per step / move / verdict
        ▼
StepAnimator ─► SceneModel ×2, ParticleModel, BoxModel     (C++, src/explainer)
        │                     ExplainerController (camera, subtitle, beats, word run)
        ▼
Scene.qml + StateNode / EdgeTube / ParticleDot / SnapBox     (QML module MiniCompiler.Explainer)

ExplainerPanel ─► SpeechEngine (QtSpeechEngine | PiperSpeechEngine), AiExplainer (Ollama)
```

- **Step records.** Each `AlgorithmStep` now carries a `StepDetail` (`src/core/automata/AlgorithmStep.h`):
  the kind of step (`ThompsonFragment`, `ThompsonCombine`, `SubsetMove`, `MooreRound`, …), and
  the facts of that kind: new states and transitions, the combined operands, the symbol, the
  source / move / closure sets, Moore's group splits with two witness states, the merged groups.
  `SimulationResult::stuckAt` records the index of the character where a run got stuck. The
  algorithms only record these facts; their results are the same as before.
- **`ExplanationBuilder`** (`src/core/automata/ExplanationBuilder.*`) turns those records into
  sentences with fixed templates: `forStep`, `forTraceEntry`, `verdict`. It never reads the old
  explanation text back and never guesses; the same input always gives the same sentence. It is
  in the core library, so it has no Qt dependency and is tested by `core_tests`.
- **`StepAnimator`** turns one step into scene data: which states and arrows get which tone,
  what pops in or draws in, where particles fly, which boxes snap together, with delays scaled
  by the playback speed. It only sets data; QML performs the motion. `showStep(i, false)` jumps
  straight to the end state of step i (scrubbing).
- **`SceneModel`** is one automaton of the scene as list models (states, arrows) plus their
  effects. There are two: the automaton of the stage, and the input NFA drawn above it during
  the subset construction. Positions come from **`SceneLayout`** (the same layered left-to-right
  placement as the 2D drawing, pushed forward or back in depth per column; no randomness).
- **`ExplainerController`** is what QML sees as `controller`: the layers, particles, boxes,
  camera targets (whole stage and focus box), subtitle, word strip and token. Everything runs in
  "beats" (one step, one move of a word, the verdict). A beat ends when both its animation and
  its narration are over; then `beatFinished()` lets the page move on.
- **Arrows**: all arrows share **one** template mesh (`EdgeMeshGeometry`). Each vertex only
  stores where it sits on the arrow; the vertex shader `edge.vert` (with `edge.frag`, a
  `CustomMaterial`) bends it along the arrow's Bézier curve. So arrows can move, draw in, be
  dashed (ε) and glow without any mesh being rebuilt, and no C++ allocation happens per frame.
- **`SpeechEngine`** (`ISpeechEngine`): `QtSpeechEngine` uses `QTextToSpeech` with the `sapi`
  engine named explicitly (offline Windows voices); `PiperSpeechEngine` runs `piper.exe` and plays
  the WAV it writes. `createSpeechEngine()` picks Piper only when both of its files exist. Each
  engine emits `finished()` exactly once per sentence, also after an error.
- **`AiExplainer`**: the optional Ask why client described above. It always ends with
  `answered(text, fromAi)`: the model's text, or the template sentence on any error.
- **`ExplainerPanel`** builds the NARRATION and ASK WHY cards and owns the settings, the speech
  engine and the AI client. **`Explainer3DView`** is the `QQuickWidget` that loads `Scene.qml`.

### A Qt 6.8.3 workaround

With Qt 6.8.3 the SAPI plugin crashes when `QTextToSpeech::stop()` interrupts a sentence. The
engine therefore never calls `stop()`: it cuts speech short by saying a single space. A
watchdog emits `finished()` if SAPI never reports the end of a sentence, so playback cannot
hang.

## Build and deployment

- CMake option **`ENABLE_3D_EXPLAINER`** (ON by default). It needs the Qt modules Quick,
  QuickWidgets, Quick3D and TextToSpeech (plus Network and Multimedia). If one of the first four
  is missing, the option switches itself off for that configure with a warning, and the
  Automata Lab keeps its 2D view. Installing the modules later and configuring again is enough.
  `-DENABLE_3D_EXPLAINER=OFF` turns it off on purpose.
- When it is on, the sources in `src/explainer/` are added to `CompilerStudio`, the QML files and
  the arrow shaders become the QML module `MiniCompiler.Explainer`, and `HAS_3D_EXPLAINER` is
  defined.
- The Qt add-on modules were installed with aqtinstall into `C:\Qt\6.8.3\mingw_64`:
  `qtquick3d qtshadertools qtspeech qtmultimedia`.
- `run.ps1` (also with `-BuildOnly`) runs `windeployqt` again, with
  `--qmldir src/explainer/qml`, whenever `CompilerStudio.exe` is newer than
  `build\deployed.stamp`. That copies the Qt Quick / Quick 3D / TextToSpeech DLLs and QML
  plugins next to the exe.

## Snapshot command (developer tool)

Renders the 3D scene to a PNG without opening the window:

```
build\CompilerStudio.exe --explainer-snapshot REGEX nfa|dfa|min OUT.png [WIDTHxHEIGHT] [step N [at MS]] [word W]
```

- no extra arguments: the finished automaton of that stage (default size 1280x720);
- `step N`: step N (0-based) of that stage; with `at MS` the picture is taken MS ms into the
  step's animation, without `at` it shows the step at rest;
- `word W`: runs the word test on that stage's automaton and captures the verdict.

It is the easiest way to regenerate report screenshots.

## Testing

`core_tests` has a suite **`explanation`** (`tests/explanation_tests.cpp`, run by
`.\run.ps1 -Tests`). For the four example regexes `(a|b)*abb`, `a*b+`, `(ab|c)*` and
`a(b|c)*d` it builds the NFA, DFA and minimal DFA and checks:

- every recorded step of the three stages gets a sentence that ends with a full stop, has at
  most two sentences and contains no unfilled fact (`?`);
- exact sentences for `(a|b)*abb`: the subset start step, the step D0 on `b` (with its
  ε-closure), "already D…" for a known set, and the Moore merge of D0 and D2;
- word verdicts: accepted (`aabb`, ends in D4; also the NFA run naming q13), stuck on a symbol
  outside the alphabet (`aacc`, `stuckAt == 2`, in D1), stuck on a symbol inside the alphabet
  (`ba` for `a*b+`), stuck before reading anything (`b` for `a(b|c)*d`), ending in a
  non-accepting state (`aab`), and the empty word (`(ab|c)*`);
- trace entries ("We start in D0.", "Reading 'b' from D1 takes us to D3.").

The 3D scene itself is checked by eye, with the snapshot command and in the app.

## Known limitations / not verified

- A real Ollama answer was not seen: Ollama was not installed or running on the development
  PC, so Ask why was not tried against a real model.
- A real Piper voice was not heard: no Piper model was available. Only the Windows voices were
  used.
- A sustained 60 fps was not measured.

## AI assistance

The feature was implemented with Claude Code (Anthropic) as a coding assistant, following the
student's written specification. The student specified the requirements, approved the
installs (the Qt add-on modules) and reviewed the results. The algorithms (Thompson, subset
construction, Moore) were not changed; they only record extra facts. All narration is
template-based and unit-tested. The optional language model only rephrases from the facts it
is given, and its answers are labelled "AI rephrased".

## Screenshots to retake

Any old 2D screenshot of the Automata Lab is out of date: the stage row now has the 2D / 3D
toggle and the side column has a NARRATION card. Retake those, and add:

1. **3D NFA / DFA / minimal DFA of `(a|b)*abb`**:
   ```
   build\CompilerStudio.exe --explainer-snapshot "(a|b)*abb" nfa nfa3d.png 1600x900
   build\CompilerStudio.exe --explainer-snapshot "(a|b)*abb" dfa dfa3d.png 1600x900
   build\CompilerStudio.exe --explainer-snapshot "(a|b)*abb" min min3d.png 1600x900
   ```
2. **Subset step with amber particles** (move):
   `build\CompilerStudio.exe --explainer-snapshot "(a|b)*abb" dfa subset_move.png 1600x900 step 2 at 1300`
3. **Subset step with the ε-closure spreading**:
   `build\CompilerStudio.exe --explainer-snapshot "(a|b)*abb" dfa subset_closure.png 1600x900 step 2 at 3200`
4. **Moore split**:
   `build\CompilerStudio.exe --explainer-snapshot "(a|b)*abb" min moore_split.png 1600x900 step 3 at 1900`
5. **Word accepted**:
   `build\CompilerStudio.exe --explainer-snapshot "(a|b)*abb" dfa word_accepted.png 1600x900 word aabb`
6. **Word rejected**:
   `build\CompilerStudio.exe --explainer-snapshot "(a|b)*abb" dfa word_rejected.png 1600x900 word aacc`
7. **App window with Play running** (manual): Automata Lab, `(a|b)*abb`, Build, DFA stage, Play;
   capture while a step is animating (table folded away, subtitle visible, ▸ line in the
   Algorithm Steps panel).
8. **Cinematic mode** (manual): press Cinematic mode during Play and capture the full screen.
9. **NARRATION card** (manual): the side column with Voice, the voice picker, rate and speed.
10. **Ask why card** (manual, needs Ollama running with the model): ask a question on a subset
    step and capture the answer with its "AI rephrased" badge.
