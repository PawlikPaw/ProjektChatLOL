import csv
import os
import re
import subprocess
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

# Ścieżki zakotwiczone do folderu ze skryptem (działa niezależnie od katalogu roboczego)
SCRIPT_DIR = Path(__file__).resolve().parent
DEFAULT_EXECUTABLE = (
    SCRIPT_DIR / "pi_calc.exe" if os.name == "nt" else SCRIPT_DIR / "pi_calc"
)
INTERVALS_LIST = [100_000_000, 1_000_000_000, 3_000_000_000]
THREADS_RANGE = range(1, 51)
CSV_FILE = SCRIPT_DIR / "wyniki.csv"
PLOT_FILE = SCRIPT_DIR / "wykres_pi.png"

# Wyrażenia regularne dopasowane do wyjścia programu C++
PI_PATTERN = re.compile(r"PI\s*=\s*([0-9]+(?:[.,][0-9]+)?(?:[eE][+-]?[0-9]+)?)")
TIME_PATTERN = re.compile(
    r"Czas obliczen:\s*([0-9]+(?:[.,][0-9]+)?(?:[eE][+-]?[0-9]+)?)\s*s"
)


def parse_output(output: str) -> tuple[float, str]:
    """Odczytuje czas wykonania (w sekundach) oraz obliczoną wartość PI z wyjścia C++."""
    pi_match = PI_PATTERN.search(output)
    time_match = TIME_PATTERN.search(output)

    if not pi_match or not time_match:
        raise ValueError(
            "Nie udalo sie odczytac wynikow z wyjscia programu C++.\n"
            f"Otrzymane wyjscie:\n{output}"
        )

    pi_str = pi_match.group(1).replace(",", ".")
    elapsed_sec = float(time_match.group(1).replace(",", "."))
    return elapsed_sec, pi_str


def run_benchmarks(executable: Path) -> dict[int, tuple[list[int], list[float]]]:
    """Uruchamia testy dla wszystkich kombinacji parametrów i zapisuje wyniki do CSV."""
    results: dict[int, tuple[list[int], list[float]]] = {
        intervals: ([], []) for intervals in INTERVALS_LIST
    }
    total_runs = len(INTERVALS_LIST) * len(THREADS_RANGE)
    run_index = 0

    with CSV_FILE.open(mode="w", newline="", encoding="utf-8") as csv_file:
        writer = csv.writer(csv_file, delimiter=";")
        writer.writerow(["liczba_podzialow", "liczba_watkow", "czas_s", "obliczone_pi"])

        for intervals in INTERVALS_LIST:
            print(f"\n=== Testy dla N = {intervals:,} ===".replace(",", " "), flush=True)

            for threads in THREADS_RANGE:
                run_index += 1
                proc = subprocess.run(
                    [str(executable), str(intervals), str(threads)],
                    capture_output=True,
                    text=True,
                    encoding="utf-8",
                    errors="replace",
                    check=True,
                )

                elapsed_sec, pi_str = parse_output(proc.stdout)

                results[intervals][0].append(threads)
                results[intervals][1].append(elapsed_sec)

                writer.writerow([intervals, threads, f"{elapsed_sec:.6f}", pi_str])
                csv_file.flush()

                print(
                    f"[{run_index:3d}/{total_runs}] "
                    f"watki={threads:2d} | czas={elapsed_sec:.6f} s | PI={pi_str}",
                    flush=True,
                )

    return results


def generate_plot(results: dict[int, tuple[list[int], list[float]]]) -> None:
    """Generuje wykres liniowy czasu wykonania w zależności od liczby wątków."""
    plt.figure(figsize=(11, 6))

    for intervals in INTERVALS_LIST:
        threads_list, times_list = results[intervals]
        label = f"N = {intervals:,}".replace(",", " ")
        plt.plot(
            threads_list,
            times_list,
            marker="o",
            markersize=3.5,
            linewidth=1.8,
            label=label,
        )

    plt.title("Czas obliczania liczby PI w zależności od liczby wątków")
    plt.xlabel("Liczba wątków")
    plt.ylabel("Czas wykonania [s]")
    plt.xlim(1, 50)
    plt.xticks([1, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50])
    plt.grid(True, linestyle="--", alpha=0.6)
    plt.legend(title="Liczba podziałów")
    plt.tight_layout()
    plt.savefig(PLOT_FILE, dpi=300)
    plt.close()


def print_summary(results: dict[int, tuple[list[int], list[float]]]) -> None:
    """Wypisuje najkrótszy uzyskany czas dla każdej liczby podziałów."""
    print("\n=== Podsumowanie (najkrótsze czasy) ===", flush=True)
    for intervals in INTERVALS_LIST:
        threads_list, times_list = results[intervals]
        min_idx = times_list.index(min(times_list))
        best_threads = threads_list[min_idx]
        best_time = times_list[min_idx]
        n_fmt = f"{intervals:,}".replace(",", " ")
        print(
            f"N = {n_fmt}: min czas = {best_time:.6f} s przy {best_threads} wątkach",
            flush=True,
        )


def main() -> None:
    executable = (
        Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else DEFAULT_EXECUTABLE
    )

    if not executable.is_file():
        print(
            f"Błąd: nie znaleziono pliku wykonywalnego:\n  {executable}\n"
            "Skompiluj main.cpp do pi_calc.exe w tym samym folderze co benchmark.py\n"
            "albo podaj ścieżkę ręcznie:\n"
            "  py benchmark.py C:\\sciezka\\do\\pi_calc.exe",
            file=sys.stderr,
        )
        sys.exit(1)

    try:
        results = run_benchmarks(executable)
        generate_plot(results)
        print_summary(results)
        print(f"\nZapisano wyniki do: {CSV_FILE}", flush=True)
        print(f"Zapisano wykres do: {PLOT_FILE}", flush=True)
    except subprocess.CalledProcessError as err:
        print(
            f"Błąd podczas uruchamiania programu C++ (kod: {err.returncode}).",
            file=sys.stderr,
        )
        if os.name == "nt" and (err.returncode & 0xFFFFFFFF) == 0xC0000135:
            print(
                "Przyczyna: brakuje bibliotek DLL (np. libwinpthread-1.dll / libstdc++-6.dll).\n"
                "Rozwiązanie: przekompiluj main.cpp z flagą -static "
                "lub dodaj C:\\msys64\\ucrt64\\bin do zmiennej PATH.",
                file=sys.stderr,
            )
        detail = err.stderr or err.stdout
        if detail:
            print(detail, file=sys.stderr)
        sys.exit(1)
    except ValueError as err:
        print(f"Błąd parsowania: {err}", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()