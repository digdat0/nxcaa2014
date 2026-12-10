# The ultimate base this port is at

- Base: ChanseyIsTheBest/renut_nx_ultimate_base, commit 4e6a2970 ("Ports 658-662: pgr4-nx's third render-thread
  round"), 2026-12-09.
- How: the port's first commit (41fdb5a4) was the base at port 393 (b724b9f6). Commit 522ef45f gives the port's
  history that commit as a second parent, and 6f95d61b merges 4e6a2970 into it (`git merge -X renormalize`).
- Later base ports: `git fetch <base> main`, then `git merge -X renormalize <new commit>`. The common ancestor is now
  4e6a2970, so only the new ports come in. `tools/ult_port_sync.py --range` reads only "Port N:" subjects and skips
  the base's "Ports A-B:" commits (PORTS.json works around that); the merge does not need it.
- After each sync: make the generated tree again, then the shader package and the DKSH cache when the tag changes
  (bnx7 since port 612).
