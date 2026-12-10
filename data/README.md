# Experiment data

Each folder is one experiment, with a `runs.csv` holding one row per run.

Some columns are in every file. `instance` is the instance's name, and its file is expected at
`instances/<instance>.txt` (see the [main README](../README.md)). `seed` is the run's seed. `args` is the exact
command that ran it, minus the output options, which don't change the result. `solution` is the best schedule the run found, as the
machines' job sequences, machines split by ` | ` and jobs by spaces, jobs numbered from 1, an empty field for a
machine with no job. `makespan` and `resource` are that solution's makespan and resource use, and `eval` its
evaluation, the makespan plus the resource penalty and the auxiliary term.

The code that ran the experiments and analyzed them, statistics and re-evaluation included, was only used
internally and isn't public. What's here is its input and output: every run, with the command that produced it.

The runs stop by their time limit and PT runs its replicas in 4 threads, so running `args` again gives you a run
like it, not the same numbers. The warm-up runs are the exception, since they draw one seed per sample and
repeat exactly.


## [warmup-regime](warmup-regime/runs.csv) and [warmup-precision](warmup-precision/runs.csv)

These only run the warm-up, which looks for PT's highest temperature given a target acceptance probability. The
first sweeps the target, the second the number of samples.

| Column | Meaning |
|---|---|
| `chi_0` | Target acceptance probability |
| `penalty` | Resource penalty weight (`--resc-penalty-weight`) |
| `samples` | Positive transitions to sample |
| `reference` | Whether it's one of the 3 reference runs of its instance, target and penalty, with 100000 samples |
| `attempts`, `sampled` | Attempts made, and positive transitions they gave |
| `t` | Temperature found |
| `chi` | Acceptance probability at `t` |
| `iterations` | Iterations until `chi` got to `chi_0` |
| `ess` | Effective sample size at `t` |
| `t_ref` | Mean `t` of the reference runs |
| `error` | `t / t_ref - 1` |


## [eval-aux](eval-aux/runs.csv) and [eval-lse-beta](eval-lse-beta/runs.csv)

The auxiliary term added to the evaluation to break ties between schedules with the same makespan. `eval-aux`
compares the terms and their weights, and `eval-lse-beta` tunes the sharpness of the one kept, LSE.

| Column | Meaning |
|---|---|
| `term` | `none`, `load`, `quad`, `count`, `idle` or `lse` |
| `beta` | LSE's sharpness |
| `weight` | The term's weight |
| `rpd` | `100 (makespan - best) / best` [%], with `best` the instance's best makespan over both experiments |


## [irace-pt](irace-pt/runs.csv)

Every run of the calibration with irace. The parameter columns use irace's names, and each one's solver
option is in `args`.

| Column | Meaning |
|---|---|
| `configuration` | irace's configuration ID |
| `replicas`, `mcl` | Replicas, and Markov chain length (`--pt-replica-count`, `--pt-markov-chain-length`) |
| `tuptype`, `tup` | Temperature update, and swaps between updates |
| `warmup` | Whether the warm-up sets the highest temperature |
| `tmin`, `tmax`, `tdist` | Lowest and highest temperatures, and how they're spread |
| `repair`, `discard` | Whether solutions over the budget are repaired, and discarded |
| `penalty` | Resource penalty weight |
| `eval_aux`, `lse_beta`, `eval_w` | Auxiliary term, LSE's sharpness and the term's weight |
| `cs_alternate`, `cs_first_greedy` | How the replicas build their first solutions |
| `nhs_k` | Proposals between updates of the moves' weights (`--nhs-update-period`) |


## [nhs-ablation](nhs-ablation/runs.csv)

A 2^4 factorial that turns the moves on and off. The transfer is always on.

| Column | Meaning |
|---|---|
| `combination` | The levels, as in `A+B-C+D-` |
| `swap`, `rct`, `bm_random` | Factors A, B and C, the swap, the RCT swap and transfer, and the BM transfer |
| `adaptive` | Factor D, adaptive choice of the moves (uniform when false) |
| `replication` | Replication of the combination on the instance |
| `time_s` | Run time [s] |
| `steps` | Steps of the replica that did the fewest |
| `stopped_by_time` | Whether the time limit stopped the run before its step budget |


## [li2025-comparison](li2025-comparison/runs.csv) and [li2025-training](li2025-training/runs.csv)

PT against Li et al.'s MALNS, 5 seeds per instance, under their time limit. The comparison uses the 864
instances left out of the calibration, and the training file the other 96.

| Column | Meaning |
|---|---|
| `m`, `Smax`, `Rf` | The instance's machines, maximum setup time and resource factor |
| `method` | `PT` or `MALNS` |
| `budget` | The instance's resource budget |
| `feasible` | Whether `resource <= budget` |
| `time_to_best` | When the run found its best solution [s] |
| `time_limit` | `10 m n / 1000` [s] |
| `rpd` | `100 (makespan - best) / best` [%], with `best` the instance's best feasible makespan over both methods |

## [constructive-ls](constructive-ls/runs.csv)

The three constructive heuristics on their own, and the local search started from each, on the same 864 test
instances and 5 seeds. These ran on a different machine (an i5-13600KF) from PT and MALNS (an i7-4790).

| Column | Meaning |
|---|---|
| `method` | `random`, `greedy-random`, `greedy`, or `ls-` and the one the local search started from |
| `time` | Run time [s] |
| `stop` | Why the local search stopped, at a local optimum or by its time cap |
| `rpd` | As above, but `best` is the instance's best feasible makespan over these six methods, PT and MALNS |


## Re-evaluation

Since each method computes its own makespan, every PT solution of the comparison was also evaluated again with
Li et al.'s own evaluation, rewritten apart from the solver. That's
[li2025-comparison/reevaluation.csv](li2025-comparison/reevaluation.csv), and all 4320 of them hold: same
makespan, every job once and resource within the budget.

| Column | Meaning |
|---|---|
| `machines` | Machines in the solution |
| `jobs_ok` | Whether every job shows up exactly once |
| `cmax_li2025`, `cmax_reported` | Makespan by Li et al.'s evaluation, and as PT reported it |
| `cost_li2025`, `budget` | Resource use by Li et al.'s evaluation, and the budget |
| `ok` | Whether all of the above holds |
