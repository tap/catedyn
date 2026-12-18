# Assumptions of use {#assumptions}

<!-- Copyright 2026 Timothy Place -->

What catedyn requires of its integrator and cannot check, beyond what catenae's register
requires of everything built on it
([catenae's assumptions](https://tap.github.io/catenae/api/assumptions.html)). An identifier is
catenae's where the row came from it, and is never reused.

| Assumption | What the integrator ensures | Checked |
|---|---|---|
| AOU-016 | The compiler does not reassociate floating-point arithmetic (no `-ffast-math`, `-fassociative-math` or `/fp:fast`) where `agc` is compiled: the carry that lets a slow gain arrive is a compensated sum, which reassociation removes, and the gain then stalls short of where it is going. | no |
