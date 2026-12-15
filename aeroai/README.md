# AeroAI: offline low-speed aerodynamics assistant for TI-Nspire CX II (Ndless)

AeroAI runs entirely on the calculator. It needs no Wi-Fi, no computer and no cloud connection. It can:

- **Solve free-response calculation problems** written in plain English, with step-by-step work, in SI or English units.
- **Answer theory multiple-choice questions**, giving a confidence level and the fact that supports the answer.
- **Explain concepts** ("why do wings stall?").

Target: TI-Nspire CX II / CX II CAS, **OS 6.2.0.333**, **Ndless 4.5.5-6.2.0-6.4.0** (or any Ndless that supports your OS).

## How the "AI" works (all on the calculator)

A true large language model can't run usefully on a 396 MHz ARM9 with 64 MB of RAM. It would be very slow, and worse, small models get physics calculations wrong. AeroAI uses a compact hybrid that takes a few hundred KB:

| Component | What it does |
|---|---|
| **Neural topic classifier** | An int8-quantized MLP (1024 hashed features → 48 → 9 topics) trained offline with `tools/train.py`. It runs on the calculator and steers retrieval. |
| **Retrieval engine** | Hashed TF-IDF search over 221 curated low-speed aero facts. For each option it checks direction words ("increases" or "decreases"), negations, "than" comparisons and NOT/EXCEPT questions. |
| **Problem parser** | Pulls numbers, units and variables out of free text: symbols (`CL=0.5`), phrases ("wing span of 10 m"), the units themselves, venturi stations, "sea level", "elliptic", NACA 4-digit codes, drag polars, and so on. |
| **Equation solver** | A network of 71 equations. Each step solves for one unknown numerically (bracketing plus bisection), and the steps chain until the target is found. Only the steps actually needed are shown. |
| **Answer generator** | Composes the written answer: given values, assumptions, numbered steps and the result. Numeric multiple-choice questions are solved, then matched to the closest option. |

Assumptions (standard sea level, e = 1, a0 = 2π, symmetric airfoil, and laminar or turbulent flow chosen from Re) are only applied when needed to reach the answer, and they are always printed.

## Topics covered

Standard atmosphere, ideal gas, Sutherland viscosity, speed of sound, Mach number · Bernoulli, continuity, dynamic and total pressure, Pitot-static tubes, venturis, wind-tunnel contraction, manometers, Cp, equivalent airspeed · airfoil terms, NACA 4-digit (αL=0 and cm,c/4 from thin airfoil theory), cl = a0(α − αL0), center of pressure, flaps and stall · finite wings: AR, induced drag, induced angle, lifting-line lift slope, Oswald e · Reynolds number, laminar and turbulent flat-plate boundary-layer thickness and skin friction · Kutta-Joukowski, circulation, cylinder Cp · drag polar, (L/D)max, CL\*, V\*, stall speed, power and thrust required, rate of climb, glide angle and range · Prandtl-Glauert.

## Accuracy (tested on a PC build of the same code)

- **Calculations:** all 27 test problems correct (29 answer values), checked by hand.
- **Theory multiple choice:** about **80% on unseen questions**. On two fresh 20-question sets it scored 16/20 and 16/20 *before* any fixes for those sets. All 64 multiple-choice questions in the test suite now pass.
- Run `sh tests/run_tests.sh` for the full suite (93 checks).

It is a study aid, not an oracle. Check its reasoning on high-stakes work. When unsure, it shows a low confidence or says the topic is outside its knowledge base.

## Building `aeroai.tns`

You need the Ndless SDK (`nspire-gcc`, `genzehn`, `make-prg`). There are two options:

**A. GitHub Actions (no local setup).** Push this folder to a GitHub repository. Open the **Actions** tab and run **"Build AeroAI .tns"**, then download the `aeroai-tns` artifact. The first run builds the ARM toolchain, which takes about 30–60 minutes. Later runs use a cache and take a few minutes.

**B. Local build (Linux, WSL or macOS).** Follow the Ndless SDK instructions in https://github.com/ndless-nspire/Ndless. In short:
```sh
git clone --recursive https://github.com/ndless-nspire/Ndless.git
cd Ndless/ndless-sdk/toolchain && ./build_toolchain.sh && cd ..
export PATH="$PWD/toolchain/install/bin:$PWD/bin:$PATH"
make            # builds the SDK libraries
cd /path/to/aeroai && make      # -> aeroai.tns
```

**PC test build:** `make host` produces `./aeroai_host`. Run it with no arguments for the menu, or as `./aeroai_host file.txt` for batch mode.

## Installing and running

1. Send `aeroai.tns` to the calculator with TI-Nspire Computer Link / Student Software, or TiLP. Any folder works.
2. Make sure Ndless is active (after a reboot, run `ndless_installer` again).
3. Open `aeroai` from My Documents.

## Using it

```
1 Ask / solve   2 Multiple choice
3 Guided solver 4 Equation list
5 Batch file    6 Help    0 Quit
```

- **1 Ask:** type any problem or question. Examples:
  - `A wing with S=16 m^2, AR=8 flies at 60 m/s at sea level, CL=0.5, e=0.9. Find lift and induced drag.`
  - `NACA 2412 at 4 deg. find cl and cm`
  - `Which reduces induced drag? A) lower AR B) higher AR C) more camber` (options can be typed inline)
  - If it finds values but no target, it asks "Find what?"
- **2 Multiple choice:** enter the question, then options A, B, C… one per line. Leave a line blank to finish.
- **3 Guided solver:** the fastest way to type on the keypad. Enter `V=50 m/s, c=0.3 m, h=1000 m`, then a blank line, then the target, e.g. `Re`. Type `?` to list the symbols.
- **5 Batch:** put questions in `/documents/aeroai/questions.txt.tns` (plain text with a blank line between problems; options on lines starting `A)`). Answers are written to `answers.txt.tns`. If your transfer software won't send a plain text file, use Ask mode instead.

Typing tips: `^` for powers, `1.5e5` or `1.5x10^5` for scientific notation, `deg` for degrees. Units understood include m, ft, km, m/s, ft/s, km/h, mph, knots, Pa, kPa, atm, psi, lb/ft^2, N, lb, kg, slug, K, C, F, kg/m^3, slug/ft^3, /deg, /rad, W, hp. Long output pauses with `-- more --`; press any key.

## Extending the knowledge

Add lines to `tools/kb.txt` (`TOPIC|fact`, one relation per fact works best). Then run `make model` to retrain the classifier and regenerate the headers, then rebuild. Equations live in `src/solver.c` (the `EQS[]` table) and phrases and units in `src/vars.c`.

## Files

`src/` C sources (C99, no dependencies beyond the Ndless SDK and nspireio) · `tools/train.py` trainer and header generator (Python 3 + NumPy) · `tests/` regression suite · `examples/questions.txt` batch example · `.github/workflows/build-tns.yml` cloud build.
