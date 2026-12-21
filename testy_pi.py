```python
#!/usr/bin/env python3
"""
@file test_pi.py
@brief Automatyczne testowanie wielowątkowego programu C++ obliczającego PI.

Skrypt:
  1. Uruchamia program C++ dla trzech wartości liczby podziałów:
       - 100 000 000
       - 1 000 000 000
       - 3 000 000 000
  2. Dla każdej wartości testuje od 1 do 50 wątków.
  3. Zapisuje wyniki do pliku wyniki.csv.
  4. Generuje wykres czasu wykonania zależnego od liczby wątków.
  5. Zapisuje wykres do pliku wyniki.png.

Użycie:
    python test_pi.py

lub:

    python test_pi.py ./pi

Wymagania:
    Python 3
    matplotlib
"""

import csv
import os
import re
import subprocess
import sys
import time

import matplotlib.pyplot as plt


# ---------------------------------------------------------------------------
# Konfiguracja testów
# ---------------------------------------------------------------------------

PARTITIONS = [
    100_000_000,
    1_000_000_000,
    3_000_000_000,
]

THREADS = range(1, 51)

CSV_FILE = "wyniki.csv"
PLOT_FILE = "wyniki.png"

# Domyślna nazwa programu C++.
DEFAULT_EXECUTABLE = "./pi"


def run_test(executable, partitions, threads):
    """
    @brief Uruchamia pojedynczy test programu C++.

    @param executable Ścieżka do programu wykonywalnego.
    @param partitions Liczba podziałów całki.
    @param threads Liczba wątków.
    @return Krotka (czas, pi).

    Program C++ otrzymuje parametry:
        <liczba_podziałów> <liczba_wątków>
    """

    command = [
        executable,
        str(partitions),
        str(threads),
    ]

    try:
        # Pomiar czasu wykonywany również tutaj, niezależnie od pomiaru
        # przeprowadzanego przez program C++. Do CSV zapisujemy jednak
        # czas zwrócony przez program C++, aby pomiar dotyczył obliczeń
        # algorytmu.
        result = subprocess.run(
            command,
            capture_output=True,
            text=True,
            check=True,
        )

    except subprocess.CalledProcessError as error:
        print(
            f"BŁĄD: program zakończył się kodem {error.returncode}"
        )

        if error.stderr:
            print(error.stderr)

        raise

    output = result.stdout

    # Program C++ wypisuje:
    #
    #   PI = 3.141592653589793
    #   Czas obliczen: 0.123456 s
    #
    # Wyszukujemy obie wartości za pomocą wyrażeń regularnych.

    pi_match = re.search(
        r"PI\s*=\s*([0-9eE.+-]+)",
        output,
    )

    time_match = re.search(
        r"Czas obliczen:\s*([0-9eE.+-]+)\s*s",
        output,
    )

    if pi_match is None:
        raise RuntimeError(
            "Nie udało się odczytać wartości PI z programu C++.\n"
            f"Wyjście programu:\n{output}"
        )

    if time_match is None:
        raise RuntimeError(
            "Nie udało się odczytać czasu wykonania z programu C++.\n"
            f"Wyjście programu:\n{output}"
        )

    pi = float(pi_match.group(1))
    elapsed = float(time_match.group(1))

    return elapsed, pi


def save_csv(results):
    """
    @brief Zapisuje wyniki wszystkich testów do pliku CSV.

    @param results Lista słowników zawierających wyniki testów.
    """

    with open(
        CSV_FILE,
        "w",
        newline="",
        encoding="utf-8",
    ) as csv_file:

        writer = csv.writer(csv_file)

        writer.writerow([
            "liczba_podzialow",
            "liczba_watkow",
            "czas_wykonania_s",
            "PI",
        ])

        for result in results:
            writer.writerow([
                result["partitions"],
                result["threads"],
                f'{result["time"]:.9f}',
                f'{result["pi"]:.15f}',
            ])

    print(f"\nWyniki zapisano do: {CSV_FILE}")


def generate_plot(results):
    """
    @brief Generuje wykres czasu wykonania w zależności od liczby wątków.

    Dla każdej liczby podziałów tworzona jest osobna seria danych.

    @param results Lista słowników zawierających wyniki testów.
    """

    plt.figure(figsize=(12, 7))

    for partitions in PARTITIONS:
        selected = [
            result
            for result in results
            if result["partitions"] == partitions
        ]

        x = [
            result["threads"]
            for result in selected
        ]

        y = [
            result["time"]
            for result in selected
        ]

        plt.plot(
            x,
            y,
            marker="o",
            markersize=3,
            linewidth=1.5,
            label=f"{partitions:,}".replace(",", " "),
        )

    plt.title(
        "Czas wykonania obliczeń PI w zależności od liczby wątków"
    )

    plt.xlabel("Liczba wątków")
    plt.ylabel("Czas wykonania [s]")

    plt.xticks(range(1, 51, 2))

    plt.grid(True, alpha=0.3)
    plt.legend(title="Liczba podziałów")

    plt.tight_layout()
    plt.savefig(PLOT_FILE, dpi=150)
    plt.close()

    print(f"Wykres zapisano do: {PLOT_FILE}")


def main():
    """
    @brief Główna funkcja skryptu.
    """

    # Ścieżkę do programu można przekazać jako pierwszy argument.
    if len(sys.argv) > 1:
        executable = sys.argv[1]
    else:
        executable = DEFAULT_EXECUTABLE

    if not os.path.isfile(executable):
        print(
            f"BŁĄD: nie znaleziono pliku wykonywalnego: "
            f"{executable}"
        )
        print(
            "\nPrzykład użycia:\n"
            "  python test_pi.py ./pi"
        )
        return 1

    # Na systemach Unix sprawdzamy również, czy plik jest wykonywalny.
    if os.name != "nt" and not os.access(executable, os.X_OK):
        print(
            f"BŁĄD: plik nie ma uprawnień do wykonywania: "
            f"{executable}"
        )
        return 1

    results = []

    total_tests = len(PARTITIONS) * len(THREADS)
    current_test = 0

    print("=" * 70)
    print("AUTOMATYCZNE TESTOWANIE PROGRAMU PI")
    print("=" * 70)
    print(f"Program: {executable}")
    print(f"Liczba testów: {total_tests}")
    print()

    for partitions in PARTITIONS:
        print(
            f"\nLiczba podziałów: "
            f"{partitions:,}".replace(",", " ")
        )

        for threads in THREADS:
            current_test += 1

            print(
                f"[{current_test:3d}/{total_tests}] "
                f"wątki = {threads:2d} ... ",
                end="",
                flush=True,
            )

            # Dodatkowy pomiar czasu uruchomienia procesu służy wyłącznie
            # do informacji. Do CSV zapisujemy czas obliczeń raportowany
            # przez program C++.
            start = time.perf_counter()

            elapsed, pi = run_test(
                executable,
                partitions,
                threads,
            )

            process_time = time.perf_counter() - start

            results.append({
                "partitions": partitions,
                "threads": threads,
                "time": elapsed,
                "pi": pi,
            })

            print(
                f"czas = {elapsed:.6f} s, "
                f"PI = {pi:.15f} "
                f"(proces: {process_time:.3f} s)"
            )

    save_csv(results)
    generate_plot(results)

    print("\n" + "=" * 70)
    print("TESTOWANIE ZAKOŃCZONE")
    print("=" * 70)

    return 0


if __name__ == "__main__":
    sys.exit(main())
```