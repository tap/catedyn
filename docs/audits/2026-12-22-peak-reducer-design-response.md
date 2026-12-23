<!-- Copyright 2026 Timothy Place -->

# Response to the receive speech audit

2026-12-22. The [audit](2026-12-22-peak-reducer-design.md) reviewed 295c351.
[PLAN.md](../../PLAN.md) records the decisions. The [design](../design/peak_reducer.md)
and [experimental roadmap](../design/speech_experiments.md) describe the work.
The following dispositions preserve the original controls. Tests assigned
to the next study remain outstanding.

## The decisions

| Audit question | Interview | Disposition |
| --- | --- | --- |
| Q1 | 5 · A initially, investigate B, validate C and D | RX1. Optimize peak, examine crest factor, evaluate the limiter and speaker. Run both volume experiments. |
| Q2 | 6 · B and D | RX2. Replace an immediate bank implementation with one broader comparison. Hold production. A documented stop is a successful research outcome. |
| Q3 | 7 · D | RX3. Sweep latency independently. Keep a 5 ms preference and a conditional 10 ms exception. Investigate available host buffers. |
| Q4 | 8 · D incorporating B and conditional C | RX4. Complete the Python paper reference and finite-grid comparison. Require opportunity before a fitted C++ sketch. Defer a production stage. |

## Major

| Finding | Response and next check |
| --- | --- |
| 1 | RX1. Keep the A/B contrast. Remove future-dependent gain and DC conditioning from live trials. Verify prefix invariance beyond declared lookahead. |
| 2 | RX1 and RX2. Preserve C–E as diagnostics. Test fixed volume and maximum usable volume with calibrated limits and causal protection. Record the binding constraint. |
| 3 | RX3. Keep the limiter. Sweep the collision pair through all offsets, signs and repeated events. Charge the guard or validation hop to the latency comparison. |
| 4 | RX4. Keep continuous state for the incumbent. Bound initial error and tail for each challenger. Test replay against persistent output at history boundaries. |
| 5 | RX3 and RX4. Independent fixed sections first if warranted. Prove wrap and worst callback. Keep fitted delays separate from a fixed-M interface and count all scheduling delay. |

## Minor

| Finding | Response |
| --- | --- |
| 6 | The original padded corpus is unaffected. Before generalizing the helper, reject incomplete input or pad and crop. Carry partial streaming hops across calls. Test H−1, H, H+1, empty input and flush. |
| 7 | Specify ties and switching equality. Reverse branch order as a sensitivity check and test the next hop. |
| 8 | Budget independent rings, actual state, alignment, configuration, scratch and stack. Retain the shared-ring estimate as a labeled hypothesis. Test saturation and silence separately. |
| 9 | Separate continuous, replay, sparse and fixed-bank budgets. Benchmark boundary work and distinguish endpoint and fallback lag requirements. |
| 10 | Corrected Y1 and the design's upstream discussion to E22. E2 concerns the namespace. No change to Y1's approved scope. |

## Notes

| Finding | Response |
| --- | --- |
| 11 | Replace assumed loads with measured mounted behavior for the acceptance runs. Include thermal time scale, piezo current and reconstruction. Retain the three models as sensitivity checks. |
| 12 | Hold out talkers and calls, evaluate decoded speech, use a post-processing echo reference and report blind listening separately from delivered level. |

## Effect on the plan

The recommendation today is to continue the bounded study and hold the
adaptive stage. The audit's smaller-bank suggestion establishes a comparator,
not a production choice. Publish an updated assessment at each exit, even
if the evidence supports ending the work. No Y11 change, pin advance or
automatic implementation follows from this decision.
