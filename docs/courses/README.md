| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-09-15 |

# Courses served by the bench

The bench is teaching equipment for three courses; the V3 milestone (student
package) delivers their material from this folder. All bench development is
intended for submission to *IEEE Control Systems Magazine*, Focus on
Education, so the structure per course is a requirement of the project, not a
convenience.

| Course | Acronym | What students do with the bench | Firmware profile (open, see architecture) |
|---|---|---|---|
| Veículos Aéreos Autônomos | VAA | modelling, identification, attitude-like control of the 1-DoF arm; complex systems, messaging acceptable | RTOS candidate |
| Veículos Aéreos Não Tripulados | VANT | actuation and sensing chain, ESC/motor characterization, telemetry | RTOS candidate |
| Controle Digital | — | discrete controllers (P, PID, LQR) on a lean firmware; the code as it is today | bare metal, lean |

## Layout (to be filled in V3)

```text
docs/courses/
  README.md        this page
  vaa/             exercises, expected results, grading notes
  vant/
  controle-digital/
```

Each exercise is a runbook plus the expected data; runbooks of the bench
procedures live in [docs/runbooks](../runbooks/README.md).
