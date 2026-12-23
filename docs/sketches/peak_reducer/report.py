# Copyright 2026 Timothy Place
"""Paired synthetic controls. Run from this directory after trial.py."""
import csv
import numpy as np
import matplotlib.pyplot as plt
from trial import DRIVES, LOOK


def read():
    with open("trial.csv") as file:
        rows = list(csv.DictReader(file))
    data = {
        (r["load"], r["method"], int(r["look"]), r["split"], int(r["drive"]), r["clip"]): r
        for r in rows
    }
    assert len(data) == len(rows) == 4788
    return data


def summarize(data):
    loads = sorted({k[0] for k in data})
    methods = list(dict.fromkeys(k[1:3] for k in data))

    def series(load, m, group, d, key):
        return np.array(
            [
                float(data[(load,) + m + (group, d, c)][key])
                for c in sorted({k[-1] for k in data if k[3] == group})
            ]
        )

    for load in loads:
        for mode in ("fixed", "ladder"):
            settings = {}
            for m in methods:
                setting = None
                for d in DRIVES:
                    if not series(load, m, "development", d, "pass_screen").all():
                        break
                    setting = d
                settings[m] = 9 if mode == "fixed" else setting

            def values(m, key="proxy", group="held"):
                return series(load, m, group, settings[m], key)

            eligible = [
                m
                for m in methods[:5]
                if settings[m] is not None and values(m, "pass_screen", "development").all()
            ]
            # Freeze the reference before reading held results. The fixed-volume
            # diagnostic remains paired with dry even if every path violates a limit.
            ref = max(
                eligible, key=lambda m: values(m, group="development").mean(), default=methods[0]
            )
            for m in methods:
                d = settings[m]
                row = [load, mode, *m, d, ref[0]]
                if d is None or settings[ref] is None:
                    yield row + [""] * 11
                    continue
                delta = values(m) - values(ref)
                assert len(delta) == 4
                scores = [
                    int(values(m, "pass_screen").sum()),
                    np.median(delta),
                    min(delta),
                    sum(delta < 0),
                    *delta.reshape(2, 2).mean(axis=1),
                    np.median(values(m, "output") - values(ref, "output")),
                    max(values(m, "max_gr")),
                    max(values(m, "interp_peak")),
                    max(values(m, "switches")),
                    int(values(ref, "pass_screen").sum()),
                ]
                yield row + [round(float(v), 5) for v in scores]


def plot():
    with open("summary.csv") as f:
        rows = list(csv.DictReader(f))
    with open("opportunity.csv") as f:
        grid = list(csv.DictReader(f))
    fig, axes = plt.subplots(1, 2, figsize=(11, 4), layout="constrained")
    for objective in ("peak", "delivered"):
        r = [s for s in grid if s["objective"] == objective]
        axes[0].scatter(
            [float(s["crest_db"]) for s in r], [float(s["rms_db"]) for s in r], label=objective
        )
    axes[0].set(
        xlabel="Sample peak saved (dB)",
        ylabel="Post-limiter RMS gain vs dry (dB)",
        title="Offline grid · all 12 clips · +9 dB",
    )
    for m in ("Bank 4", "Bank 8"):
        r = [
            s
            for s in rows
            if s["mode"] == "fixed" and s["method"] == m and s["load"] == rows[0]["load"]
        ]
        assert [int(s["look"]) for s in r] == list(LOOK)
        for k, style in [("median", "o-"), ("worst", "x--")]:
            axes[1].plot(np.array(LOOK) / 16, [float(s[k]) for s in r], style, label=m + " " + k)
    axes[1].set(
        xlabel="Buffer horizon (ms)",
        ylabel="Proxy gain vs " + r[0]["reference"] + " (dB)",
        title=r[0]["load"] + " · four held clips · +9 dB",
    )
    for ax in axes:
        ax.grid(alpha=0.25)
        ax.legend(fontsize=8)
    return fig


if __name__ == "__main__":
    with open("summary.csv", "w", newline="") as file:
        w = csv.writer(file, lineterminator="\n")
        w.writerow(
            "load mode method look drive reference passed median worst losses kal16 rms electrical max_gr interp_peak switches ref_passed".split()
        )
        w.writerows(summarize(read()))


def ladder():
    with open("summary.csv") as f:
        rows = list(csv.DictReader(f))
    fig, axes = plt.subplots(1, 3, figsize=(11, 4.8), sharey=True, layout="constrained")
    for ax, load in zip(axes, sorted({r["load"] for r in rows})):
        values = [r for r in rows if r["mode"] == "ladder" and r["load"] == load]
        for j, r in enumerate(values):
            ok = float(r["passed"]) == float(r["ref_passed"]) == 4
            color = "#167468" if ok else "#a34824"
            ax.plot([float(r["worst"]), float(r["median"])], [j, j], color=color)
            ax.scatter(float(r["median"]), j, marker="o" if ok else "x", c=color, s=21)
        ax.axvline(0, color="#bbc3cf", lw=1)
        ax.set(title=load, xlabel="Proxy dB vs " + values[0]["reference"], xlim=(-4.5, 0.6))
    axes[0].set_yticks(
        range(len(values)),
        [r["method"] + " · " + str(int(r["look"]) / 16) + " ms" for r in values],
        fontsize=8,
    )
    axes[0].invert_yaxis()
    return fig


def constraints():
    data = read()
    with open("summary.csv") as file:
        summary = list(csv.DictReader(file))
    with open("constraints.csv", "w", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(
            "load mode method look drive next_dev_failure held_failures max_seconds_gr max_rail_samples max_ma max_watts".split()
        )
        for s in summary:
            k = s["load"], s["method"], int(s["look"])

            def rows(group, drive):
                return [r for key, r in data.items() if key[:5] == (*k, group, drive)]

            def reasons(values):
                return (
                    " ".join(
                        sorted(
                            r["clip"] + "=" + r["reason"] for r in values if r["reason"] != "pass"
                        )
                    )
                    or "pass"
                )

            d = int(s["drive"]) if s["drive"] else None
            held = rows("held", d)
            nxt = next((v for v in DRIVES if d is None or v > d), None)
            stop = (
                "-"
                if s["mode"] == "fixed"
                else ("censored" if nxt is None else reasons(rows("development", nxt)))
            )
            writer.writerow(
                [
                    k[0],
                    s["mode"],
                    *k[1:],
                    d,
                    stop,
                    reasons(held) if held else "unavailable",
                    *[
                        max((round(float(r[key]), 6) for r in held), default="")
                        for key in ("seconds_gr", "rail_samples", "ma", "watts")
                    ],
                ]
            )


if __name__ == "__main__":
    constraints()
