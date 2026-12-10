# Source

[`MURSER/`](MURSER/) is the solver, built as a static library. [`drv/`](drv/) has the programs that link it, and
[`li2025/`](li2025/) is the command line wrapped around Li et al.'s MALNS once it's fetched (see the
[main README](../README.md)).

Inside `MURSER/`, [`murser.hpp`](MURSER/murser.hpp) defines the instance and the schedule, and
[`murser.cpp`](MURSER/murser.cpp) reads an instance file. [`decoder.hpp`](MURSER/decoder.hpp) is where a schedule
is built, changed and evaluated. Every move goes through it, and it updates the makespan, the resource use and the
evaluation incrementally instead of recomputing them.

[`constructive.cpp`](MURSER/constructive.cpp) holds the initial solutions (greedy, random and greedy-random). The
moves are in [`nhs/`](MURSER/nhs/). There are the random transfer and swap ([`random.cpp`](MURSER/nhs/random.cpp)),
their versions that pick machines by completion time ([`rct.cpp`](MURSER/nhs/rct.cpp)), and the transfer to machines
that use less resource ([`bm.cpp`](MURSER/nhs/bm.cpp), [`bm-biased.cpp`](MURSER/nhs/bm-biased.cpp)), which also
repairs solutions over the budget. [`nhs.hpp`](MURSER/nhs/nhs.hpp) picks among them, uniformly or adapting their
weights to how they do.

[`problem.cpp`](MURSER/problem.cpp) and [`replica.cpp`](MURSER/replica.cpp) connect all that to PTAPI
([notice](../external/PTAPI/NOTICE.md)). Each replica owns its random generator, its decoder and its moves, so the
threads share nothing while searching. [`warm-up.cpp`](MURSER/warm-up.cpp) can set PT's highest temperature from
the instance before the run starts.

[`solve/`](MURSER/solve/) is what the program runs, and `--solving-method` picks it. That's
[`pt.cpp`](MURSER/solve/pt.cpp) for PT (1), [`local-search.cpp`](MURSER/solve/local-search.cpp) for a plain descent
(2) and [`build-and-repair.cpp`](MURSER/solve/build-and-repair.cpp) for a single construction (0).
[`io.cpp`](MURSER/solve/io.cpp) has every option and writes the execution file.

[`hlog.c`](MURSER/hlog.c), with [`include/hlog.h`](../include/hlog.h), is the logging.
