```cpp
/**
 * @file main.cpp
 * @brief Obliczanie przybliżonej wartości liczby PI metodą całkowania numerycznego.
 *
 * Program wykorzystuje metodę prostokątów (środków przedziałów) do
 * przybliżenia całki:
 *
 *     PI = integral_0^1 4 / (1 + x^2) dx
 *
 * Obliczenia są równoleglone za pomocą std::thread.
 *
 * Program obsługuje dwa sposoby podania parametrów:
 *  1. argumenty wiersza poleceń:
 *       ./pi 100000000 8
 *  2. tryb interaktywny:
 *       ./pi
 *
 * @author
 * @date 2026
 */

#include <iostream>
#include <vector>
#include <thread>
#include <chrono>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <cmath>

/**
 * @brief Oblicza przybliżoną wartość liczby PI.
 *
 * Całka jest obliczana metodą prostokątów, wykorzystując punkty
 * znajdujące się w środkach kolejnych podprzedziałów.
 *
 * Praca jest dzielona pomiędzy określoną liczbę wątków. Każdy wątek
 * posiada własną zmienną lokalną `local_sum`, dzięki czemu nie ma
 * konieczności synchronizowania dostępu do wspólnej sumy w trakcie
 * wykonywania głównej pętli.
 *
 * @param num_intervals Liczba podziałów przedziału [0, 1].
 * @param num_threads Liczba wątków.
 * @return Przybliżona wartość liczby PI.
 *
 * @throws std::invalid_argument gdy liczba podziałów lub wątków
 *         jest mniejsza od 1.
 */
double calculate_pi(std::uint64_t num_intervals,
                    unsigned int num_threads)
{
    if (num_intervals == 0) {
        throw std::invalid_argument(
            "Liczba podzialow musi byc wieksza od zera.");
    }

    if (num_threads == 0) {
        throw std::invalid_argument(
            "Liczba watkow musi byc wieksza od zera.");
    }

    // Nie ma sensu tworzyć większej liczby wątków niż podprzedziałów.
    const unsigned int actual_threads =
        static_cast<unsigned int>(
            std::min<std::uint64_t>(num_threads, num_intervals));

    // Suma częściowa obliczana niezależnie przez każdy wątek.
    std::vector<double> partial_sums(actual_threads, 0.0);

    const double interval_width =
        1.0 / static_cast<double>(num_intervals);

    std::vector<std::thread> threads;
    threads.reserve(actual_threads);

    for (unsigned int thread_id = 0;
         thread_id < actual_threads;
         ++thread_id)
    {
        /*
         * Podział pracy:
         *
         * [start, end)
         *
         * Dzięki temu każdy podprzedział jest obsługiwany dokładnie
         * przez jeden wątek.
         */
        const std::uint64_t start =
            (num_intervals * thread_id) / actual_threads;

        const std::uint64_t end =
            (num_intervals * (thread_id + 1)) / actual_threads;

        /*
         * Lambda jest wykonywana przez konkretny wątek.
         *
         * thread_id oraz granice start/end są przechwytywane przez
         * wartość. partial_sums jest przechwytywane przez referencję,
         * ale każdy wątek zapisuje wyłącznie do własnego elementu
         * tablicy partial_sums.
         */
        threads.emplace_back(
            [&, thread_id, start, end]()
            {
                double local_sum = 0.0;

                for (std::uint64_t i = start; i < end; ++i)
                {
                    // Środek i-tego podprzedziału.
                    const double x =
                        (static_cast<double>(i) + 0.5)
                        * interval_width;

                    // f(x) = 4 / (1 + x^2)
                    local_sum +=
                        4.0 / (1.0 + x * x);
                }

                /*
                 * Każdy wątek zapisuje do innego elementu wektora,
                 * więc nie występuje tutaj data race.
                 */
                partial_sums[thread_id] = local_sum;
            });
    }

    // Oczekiwanie na zakończenie wszystkich wątków.
    for (auto& thread : threads) {
        thread.join();
    }

    // Sumowanie wyników częściowych już po zakończeniu wątków.
    double total_sum = 0.0;

    for (const double partial_sum : partial_sums) {
        total_sum += partial_sum;
    }

    // Pomnożenie sumy wartości funkcji przez szerokość podprzedziału.
    return total_sum * interval_width;
}

/**
 * @brief Pobiera parametry programu w trybie interaktywnym.
 *
 * @param num_intervals Referencja, do której zostanie zapisana
 *        liczba podziałów.
 * @param num_threads Referencja, do której zostanie zapisana
 *        liczba wątków.
 */
void read_interactively(std::uint64_t& num_intervals,
                        unsigned int& num_threads)
{
    std::cout << "Podaj liczbe podzialow przedzialu [0, 1]: ";
    std::cin >> num_intervals;

    std::cout << "Podaj liczbe watkow: ";
    std::cin >> num_threads;

    if (!std::cin || num_intervals == 0 || num_threads == 0) {
        throw std::invalid_argument(
            "Nieprawidlowe parametry.");
    }
}

/**
 * @brief Pobiera parametry programu z argumentów wiersza poleceń.
 *
 * @param argc Liczba argumentów.
 * @param argv Tablica argumentów.
 * @param num_intervals Referencja na liczbę podziałów.
 * @param num_threads Referencja na liczbę wątków.
 * @return true, jeżeli argumenty zostały poprawnie odczytane.
 * @return false, jeżeli należy przejść do trybu interaktywnego.
 */
bool read_arguments(int argc,
                    char* argv[],
                    std::uint64_t& num_intervals,
                    unsigned int& num_threads)
{
    if (argc == 1) {
        return false;
    }

    if (argc != 3) {
        throw std::invalid_argument(
            "Uzycie: ./pi <liczba_podzialow> <liczba_watkow>");
    }

    try {
        num_intervals = std::stoull(argv[1]);
        num_threads = static_cast<unsigned int>(
            std::stoul(argv[2]));
    }
    catch (const std::exception&) {
        throw std::invalid_argument(
            "Argumenty musza byc poprawnymi liczbami calkowitymi.");
    }

    if (num_intervals == 0 || num_threads == 0) {
        throw std::invalid_argument(
            "Liczba podzialow i watkow musi byc wieksza od zera.");
    }

    return true;
}

/**
 * @brief Funkcja główna programu.
 *
 * @param argc Liczba argumentów wiersza poleceń.
 * @param argv Tablica argumentów wiersza poleceń.
 * @return Kod zakończenia programu.
 */
int main(int argc, char* argv[])
{
    try {
        std::uint64_t num_intervals = 0;
        unsigned int num_threads = 0;

        if (!read_arguments(
                argc,
                argv,
                num_intervals,
                num_threads))
        {
            read_interactively(
                num_intervals,
                num_threads);
        }

        std::cout << "\nParametry obliczen:\n";
        std::cout << "  Liczba podzialow: " << num_intervals << '\n';
        std::cout << "  Liczba watkow:    " << num_threads << '\n';

        /*
         * Pomiar obejmuje właściwe obliczenia równoległe.
         *
         * Pomiar rozpoczyna się bezpośrednio przed wywołaniem
         * calculate_pi(), a kończy po jego zakończeniu.
         */
        const auto start_time =
            std::chrono::high_resolution_clock::now();

        const double pi = calculate_pi(
            num_intervals,
            num_threads);

        const auto end_time =
            std::chrono::high_resolution_clock::now();

        const std::chrono::duration<double> elapsed =
            end_time - start_time;

        std::cout << std::fixed << std::setprecision(15);

        std::cout << "\nWynik:\n";
        std::cout << "  PI = " << pi << '\n';

        std::cout << std::setprecision(6);
        std::cout << "  Czas obliczen: "
                  << elapsed.count()
                  << " s\n";

        return 0;
    }
    catch (const std::exception& exception) {
        std::cerr << "Blad: "
                  << exception.what()
                  << '\n';

        return 1;
    }
}
```