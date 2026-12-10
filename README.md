# MURSER

![C++23](https://img.shields.io/badge/C%2B%2B-23-00599C?logo=cplusplus&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-3.28%2B-064F8C?logo=cmake&logoColor=white)
![Linux](https://img.shields.io/badge/platform-Linux-FCC624?logo=linux&logoColor=black)
![Windows](https://img.shields.io/badge/platform-Windows%20(MinGW)-0078D6)
![License](https://img.shields.io/badge/license-MIT%20%2F%20CC%20BY--NC-blue)

MURSER is a solver for a scheduling problem. Jobs have to be assigned to unrelated parallel machines and
sequenced on them so that the last one finishes as early as possible, that is, minimizing the makespan. Each
machine takes its own time on each job, and moving from one job to the next costs a setup time that depends on
the machine and on both jobs. A job can't start before its release date, and each job consumes some resource on
the machine it runs on, out of a budget the whole schedule shares.
Under the [Graham notation](https://doi.org/10.1016/S0167-5060%2808%2970356-X) it can be expressed as:

```math
R_{ m } \; \mid \;
s_{ i , j , k } \, , r_{ j } \, ,  \mathcal{ U } \leq \hat{ U } \; \mid \;
C_{ \max }
```

The search is a Parallel Tempering (PT). Several replicas of the search run in parallel, each at its own
temperature, and now and then they swap solutions. The hot ones wander, and the cold ones refine what reaches
them. The PT itself comes from [PTAPI](https://github.com/ALBA-CODES/PTAPI).

This is the code and the data of my undergraduate monograph at the Universidade Federal de Ouro Preto*.
Everything is open so that others can check the results, reuse them and take the research on this problem further.

- [`src/`](src/) has the solver and the programs, with a walk through the code.
- [`data/`](data/) has every run of the experiments, and what each column means.
- [`scripts/`](scripts/) and [`patches/`](patches/) fetch the instances and Li et al.'s MALNS, and adapt the latter.
- [`external/`](external/) has PTAPI and CLI11, each under its own license.


## Building

You need Linux, CMake 3.28 or later and GCC 13 or later.
Windows with MinGW will work just fine.
Else, you'll have to adapt it and make it work yourself.
Having the prerequisites, building will be as easy as running:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

The solver ends up in `bin/cmake-exe/solve-MURSER`. To run it on an instance:

```sh
bin/cmake-exe/solve-MURSER --instance-filename instances/M10_N150_P1_P99_S1_S124_alpha0.05_Rf0.20_1.txt --random-seed 1
```

`--help` lists every option. It prints the evaluation of the solution it found, and
`--output-execution-filename <file>` saves the whole run, solution included. How the code is laid out is in
[src/README.md](src/README.md).


## Instances

The instances are the ones of [Li et al. (2025)](https://github.com/19155162659/experimental-data-and-source-code/tree/UMRSRC)
and aren't in this repository. [scripts/fetch-li2025.sh](scripts/fetch-li2025.sh) downloads them into `instances/`, along with their MALNS,
the method compared against. The MALNS goes to `external/li2025/` with [patches/li2025-MALNS.patch](patches/li2025-MALNS.patch)
applied, so that it runs one instance per call and times itself on the wall clock, like the solver. Build again
afterwards and `bin/cmake-exe/li2025-malns` shows up too.


## Experiment data

`data/` has every run of the experiments, one CSV per experiment. Each row carries the exact command
that ran it and the solution it found, and [data/README.md](data/README.md) explains the columns. The runs stop by time and use
4 threads, so running a command again gives you a run like it, not the same numbers.

The configuration of the final comparison is the `args` of any PT row in [data/li2025-comparison/runs.csv](data/li2025-comparison/runs.csv).


## License

The code here is under the MIT license ([LICENSE](LICENSE)), except what's in `external/`. PTAPI is under
CC BY-NC 4.0 ([external/PTAPI/NOTICE.md](external/PTAPI/NOTICE.md)), and since the solver is built on it, the solver as a whole can't be used
commercially. CLI11 is under the BSD 3-Clause license.
