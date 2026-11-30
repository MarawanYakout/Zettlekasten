"""
-----------------------------------------------------------------------------
17_concurrency.py - Threads, Processes, asyncio and the GIL

Concept: Doing several things at once. CONCURRENCY means dealing with many
         tasks whose lifetimes overlap; PARALLELISM means literally running
         on several CPU cores at the same instant. We cover the Global
         Interpreter Lock (GIL) and why it matters, threads and locks (with
         a deterministic race condition), thread pools, queues, process
         pools for CPU-bound work, and asyncio's cooperative coroutines.
Use Case: Web scrapers and API clients that wait on the network (threads or
          asyncio), number crunching that needs every core (processes),
          and servers handling thousands of connections (asyncio).
-----------------------------------------------------------------------------

The `if __name__ == "__main__":` guard at the bottom is MANDATORY here: the
process pool starts fresh interpreters that IMPORT this file, and without
the guard each of them would start its own pool, recursively.
"""

import asyncio
import concurrent.futures
import dis
import multiprocessing
import os
import pickle
import queue
import sys
import threading
import time


# -----------------------------------------------------------------------------
# Functions used by worker processes must live at MODULE LEVEL: they are sent
# to the workers by name (pickled), and the workers import this file to find
# them. Lambdas and nested functions cannot be pickled.
# -----------------------------------------------------------------------------
def count_primes(bounds):
    """CPU-bound work: count primes in [start, stop) by trial division."""
    start, stop = bounds
    count = 0
    for n in range(max(start, 2), stop):
        if all(n % d for d in range(2, int(n ** 0.5) + 1)):
            count += 1
    return count


def fake_download(url):
    """I/O-bound work: sleeping stands in for waiting on the network.
    time.sleep RELEASES the GIL, just like real socket reads do."""
    time.sleep(0.05)
    return f"{url} ({len(url)} bytes)"


def unsafe_increment(shared, barrier):
    value = shared["count"]          # 1. READ the shared value
    barrier.wait(timeout=5)          # 2. wait until BOTH threads have read
    shared["count"] = value + 1      # 3. WRITE back a now-stale result


def safe_increment(shared, lock):
    with lock:                       # only one thread at a time in here
        value = shared["count"]
        time.sleep(0.001)            # widen the window: still safe
        shared["count"] = value + 1


async def fetch(name, delay, log):
    """A coroutine: `await` hands control back to the event loop."""
    log.append(f"start {name}")
    await asyncio.sleep(delay)       # non-blocking wait
    log.append(f"end   {name}")
    return f"{name}:ok"


async def limited_fetch(name, delay, semaphore, log):
    async with semaphore:            # at most N coroutines inside at once
        return await fetch(name, delay, log)


def blocking_io():
    """A legacy blocking function we must call from async code."""
    time.sleep(0.05)
    return "blocking result"


async def async_demo():
    # -------------------------------------------------------------------------
    # STEP 7: asyncio - Cooperative Concurrency in ONE Thread
    # An EVENT LOOP runs many coroutines in a single thread. A coroutine
    # runs until it hits `await` on something not ready yet (network,
    # timer), then the loop switches to another ready coroutine. No locks
    # are needed between awaits, and 10,000 idle connections cost little
    # memory (a coroutine is far lighter than a thread).
    # Pitfall: a blocking call (time.sleep, requests.get, heavy CPU) inside
    # a coroutine freezes EVERY task. Use await-able libraries, or push
    # blocking code to a thread with asyncio.to_thread().
    # Industrial Note: `python -X dev` turns on asyncio debug mode, which
    # logs coroutines that block the loop for more than 100 ms.
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: asyncio ===")
    log = []
    start = time.perf_counter()
    results = await asyncio.gather(          # run concurrently, keep order
        fetch("users", 0.10, log),
        fetch("orders", 0.05, log),
        fetch("prices", 0.15, log),
    )
    elapsed = time.perf_counter() - start
    print("results (in call order):", results)
    print("event order            :", log)
    print("took about the LONGEST delay, not the sum:", elapsed < 0.28)

    # A Semaphore limits concurrency, e.g. to be polite to an API.
    log.clear()
    semaphore = asyncio.Semaphore(2)
    await asyncio.gather(*(limited_fetch(f"page{i}", 0.02 * (i + 1),
                                         semaphore, log) for i in range(4)))
    print("with Semaphore(2)      :", log)

    # Timeouts: cancel a coroutine that takes too long.
    try:
        await asyncio.wait_for(asyncio.sleep(10), timeout=0.05)
    except asyncio.TimeoutError:             # alias of TimeoutError in 3.11+
        print("wait_for timed out after 0.05 s and cancelled the sleep")

    # Blocking code runs in a worker thread while the loop stays free.
    result, _ = await asyncio.gather(asyncio.to_thread(blocking_io),
                                     asyncio.sleep(0.01))
    print("asyncio.to_thread      :", result)

    # create_task schedules a coroutine to run "in the background".
    task = asyncio.create_task(fetch("background", 0.01, []))
    print("task done right away?  :", task.done())
    print("awaited task result    :", await task)

    # 3.11+ TaskGroup: structured concurrency - if one task fails, the
    # others are cancelled and errors are raised together.
    if hasattr(asyncio, "TaskGroup"):
        async with asyncio.TaskGroup() as group:
            first = group.create_task(fetch("tg-a", 0.01, []))
            second = group.create_task(fetch("tg-b", 0.02, []))
        print("TaskGroup (3.11+)      :", first.result(), second.result())
    else:
        print("TaskGroup needs Python 3.11+; gather() is the 3.10 tool")


def main():
    # -------------------------------------------------------------------------
    # STEP 1: The GIL in One Paragraph
    # CPython manages memory with REFERENCE COUNTS stored in every object.
    # Updating them from several threads at once would corrupt them, so
    # CPython uses one Global Interpreter Lock: only the thread holding it
    # may execute Python bytecode. Threads take turns, switching every few
    # milliseconds (the "switch interval") or whenever a thread blocks.
    # Consequences:
    #   * I/O-bound work (network, disk, sleep): threads help a lot, the
    #     GIL is released while waiting.
    #   * CPU-bound pure-Python work: threads do NOT run in parallel; use
    #     processes (or C extensions like NumPy that release the GIL).
    # Python 3.13+ also ships an optional "free-threaded" build (python3.13t
    # / python3.14t) without a GIL - still maturing in the ecosystem.
    # -------------------------------------------------------------------------
    print("=== STEP 1: environment ===")
    print("switch interval (s)    :", sys.getswitchinterval())
    gil_check = getattr(sys, "_is_gil_enabled", None)       # 3.13+
    print("GIL enabled            :", gil_check() if gil_check else True)
    print("CPU cores available    :", (os.cpu_count() or 1) >= 1)
    print("threads alive now      :", threading.active_count())

    # -------------------------------------------------------------------------
    # STEP 2: Starting and Joining Threads
    # A Thread runs `target(*args)` concurrently with the main thread.
    # start() launches it; join() waits for it to finish. Threads share all
    # memory in the process - convenient and dangerous.
    # daemon=True threads are killed abruptly when the program exits; use
    # them only for work that may safely be lost.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: threads ===")
    results = []                     # list.append is thread-safe in CPython

    def worker(name):
        results.append(fake_download(name))

    threads = [threading.Thread(target=worker, args=(f"file{i}",),
                                name=f"worker-{i}") for i in range(3)]
    start = time.perf_counter()
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join()                # ALWAYS join (or use a pool)
    elapsed = time.perf_counter() - start
    print("results (sorted)       :", sorted(results))
    print("3 x 0.05 s of waiting overlapped:", elapsed < 0.14)

    # -------------------------------------------------------------------------
    # STEP 3: Race Conditions and Locks
    # `count += 1` is several bytecode steps (load, add, store). If a thread
    # switch lands between the load and the store, an update is LOST. Real
    # races are rare and random, which makes them nightmares to debug; the
    # Barrier below forces the bad interleaving so you can see it every
    # time. A Lock (mutex) makes the read-modify-write sequence ATOMIC.
    # Industrial Note: protect shared mutable state with a lock, or avoid
    # sharing entirely - pass messages through a queue.Queue instead.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: race condition and Lock ===")
    steps = [ins.opname for ins in
             dis.get_instructions(compile("count += 1", "<race>", "exec"))]
    print("'count += 1' is several steps:", steps)
    shared = {"count": 0}
    barrier = threading.Barrier(2)
    racers = [threading.Thread(target=unsafe_increment, args=(shared, barrier))
              for _ in range(2)]
    for thread in racers:
        thread.start()
    for thread in racers:
        thread.join()
    print("2 unsafe increments gave:", shared["count"], "<- one update lost")
    shared = {"count": 0}
    lock = threading.Lock()
    workers = [threading.Thread(target=safe_increment, args=(shared, lock))
               for _ in range(10)]
    for thread in workers:
        thread.start()
    for thread in workers:
        thread.join()
    print("10 locked increments gave:", shared["count"])

    # -------------------------------------------------------------------------
    # STEP 4: Thread Pools (concurrent.futures)
    # Creating threads by hand is error-prone. An EXECUTOR keeps a pool of
    # workers and hands back FUTURES - placeholders for results that will
    # exist later. executor.map keeps input order; as_completed yields
    # futures as they finish. Exceptions raised in a worker are re-raised
    # when you call future.result().
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: ThreadPoolExecutor ===")
    urls = [f"https://example.com/page{i}" for i in range(5)]
    start = time.perf_counter()
    sequential = [fake_download(url) for url in urls]
    sequential_time = time.perf_counter() - start
    start = time.perf_counter()
    with concurrent.futures.ThreadPoolExecutor(max_workers=5) as executor:
        pooled = list(executor.map(fake_download, urls))
    pooled_time = time.perf_counter() - start
    print("same results           :", pooled == sequential)
    print("pool faster than a loop:", pooled_time < sequential_time)

    def may_fail(n):
        if n == 2:
            raise ValueError(f"item {n} is corrupt")
        return n * n

    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as executor:
        futures = {executor.submit(may_fail, n): n for n in range(4)}
        outcomes = {}
        for future in concurrent.futures.as_completed(futures):
            try:
                outcomes[futures[future]] = future.result()
            except ValueError as error:
                outcomes[futures[future]] = f"error: {error}"
    print("per-item outcomes      :", dict(sorted(outcomes.items())))

    # -------------------------------------------------------------------------
    # STEP 5: Producer / Consumer with queue.Queue
    # queue.Queue is a thread-safe FIFO with its own internal lock. A
    # SENTINEL value (here None) tells consumers there is no more work.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: queue.Queue ===")
    jobs = queue.Queue(maxsize=3)    # bounded: producers wait if it is full
    processed = []

    def consumer():
        while (job := jobs.get()) is not None:
            processed.append(job.upper())
            jobs.task_done()
        jobs.task_done()             # account for the sentinel too

    consumer_thread = threading.Thread(target=consumer)
    consumer_thread.start()
    for job in ["parse", "resize", "upload", "notify"]:
        jobs.put(job)
    jobs.put(None)                   # sentinel: stop
    jobs.join()                      # wait until every item is task_done()
    consumer_thread.join()
    print("processed in FIFO order:", processed)

    # -------------------------------------------------------------------------
    # STEP 6: Process Pools for CPU-bound Work
    # Each worker PROCESS has its own interpreter and its own GIL, so
    # pure-Python number crunching really runs in parallel. The price:
    # starting processes takes time, and arguments/results are PICKLED
    # (serialized) to cross process boundaries. Use it for chunky tasks.
    # The "spawn" start method (default on Windows/macOS) starts a clean
    # interpreter; we choose it explicitly so the demo behaves the same on
    # every OS ("fork" copies a process that may hold locks from threads).
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: ProcessPoolExecutor ===")
    chunks = [(0, 5_000), (5_000, 10_000), (10_000, 15_000), (15_000, 20_000)]
    context = multiprocessing.get_context("spawn")
    with concurrent.futures.ProcessPoolExecutor(max_workers=2,
                                                mp_context=context) as pool:
        counts = list(pool.map(count_primes, chunks))
    print("primes per chunk       :", counts)
    single_process = count_primes((0, 20_000))
    print("primes below 20,000    :", sum(counts),
          "| same as single process:", sum(counts) == single_process)
    try:
        pickle.dumps(lambda: None)
    except (pickle.PicklingError, AttributeError) as error:
        print("lambdas cannot be sent to processes:", type(error).__name__)

    asyncio.run(async_demo())        # creates the event loop, runs, closes

    # -------------------------------------------------------------------------
    # STEP 8: Choosing a Model
    #   Waiting on I/O, a few dozen tasks   -> ThreadPoolExecutor
    #   Waiting on I/O, thousands of tasks  -> asyncio (+ async libraries)
    #   CPU-heavy pure Python               -> ProcessPoolExecutor
    #   CPU-heavy numeric arrays            -> NumPy & co. (release the GIL)
    # Industrial Note: concurrency multiplies complexity. Measure first;
    # often a better algorithm or a batch API call beats any parallelism.
    # -------------------------------------------------------------------------
    print("\n=== STEP 8: done ===")
    print("threads alive at the end:", threading.active_count())
    return 0


if __name__ == "__main__":
    sys.exit(main())
