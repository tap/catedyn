# Peak reduction for speech

Read the [design](../../design/peak_reducer.md) first. GitHub displays the executed
[receive](receive.ipynb), [speaker](speakers.ipynb) and [Cortex-M0](cortex-m0.ipynb)
notebooks. The MyST project also includes the [decision notebook](decision.ipynb) and its [study report](RESULTS.md). These exploratory Python
models live outside the notebooks that exercise catedyn's C ABI.

These are the original offline controls. The [audit](../../audits/2026-12-22-peak-reducer-design.md)
separates normalization and trim effects. The [next study](../../design/speech_experiments.md)
defines calibrated comparisons and the stop decision. Keep new outputs separate
so the controls remain reproducible.

## Reproduce the figures

Run from this directory on Linux with CPython 3.11 or 3.12 and the Flite 2.2 runtime
including the US English slt, rms, awb and kal16 voice libraries. Check for
`libflite.so.1` and `libflite_cmu_us_slt.so.1` with `ldconfig -p`. The generator uses
the shared libraries directly. It synthesizes three sentences per voice locally.
No recorded conversations, external downloads of speech or device measurements are used.

```sh
python3 -m venv /tmp/catedyn-speech
. /tmp/catedyn-speech/bin/activate
python -m pip install -r requirements.txt
export OPENBLAS_NUM_THREADS=1
python generate.py
python run.py
python loads.py
python checks.py
python execute.py
python audit/lead.py
```

The execute.py command executes each Python cell and refreshes the checked-in outputs
with Matplotlib's Agg renderer. It runs code from these four notebooks and
expects ordinary Python cells. JupyterLab can also run them after the first
four baseline scripts. The decision notebook uses the checked-in summaries. To preview the book with the [MyST CLI](https://mystmd.org/guide),
run `myst start` here. The CLI is optional. Rendering can vary with fonts and
Flite versions. Run the sweep in a clean directory without extra speech files.

## Change a question

- `rx.py` contains the floating-point analysis, transition and limiter models.
  `run.py` produces results-80.csv and results-160.csv and stores aligned limiter
  outputs under outputs/. Allow about 300 MB for the generated data.
- `loads.py` reads those signals and writes speakers.csv. Edit LOADS to change
  rail, current, damping or capacitance, then rerun from `python loads.py`.
  The second notebook's show function accepts hop 80 or 160 and drive 0, 3 or 6.
- `plots.py` draws the comparisons. The M0 notebook takes a clock in MHz.
- `checks.py` expects the original corpus and sweep. It checks the analytical
  derivative, tail energy, dry baseline at each drive, peak attenuation,
  load response at resonance, silence, overdrive and electrical constraints.
- For private decoded speech, use a separate folder and call
  `study(folder=..., h=hop)` in run.py. Adapt fixture checks and example_clip
  before rebuilding. Keep real recordings out of the repository. For fixed
  volume tests, preserve calibrated input and remove both clip peak and
  post-processor RMS normalization. Apply product EQ once.

Remove speech/, outputs/ and generated CSVs when done. Keep the code, inputs and
execution command with any results used to select a production algorithm.

## Reproduce the bounded receive study

From the same environment and clean speech directory, after generate.py,
use a C++17 compiler and the pinned Python packages. The offline grid
library only scores complete clips. No C ABI or downstream pin changes.

```sh
export OPENBLAS_NUM_THREADS=1
g++ -std=c++17 -O3 -fPIC -shared -ffp-contract=off -Wall -Wextra -Werror grid.cpp -o grid.so
python opportunity.py
python trial.py
python report.py
python validate.py
python collision.py
python -c 'from pathlib import Path; from execute import refresh; refresh(Path("decision.ipynb"))'
```

The sweep regenerates trial.csv locally. Preserve the [summary](summary.csv),
[constraints](constraints.csv) and [finite search](opportunity.csv) for review.
