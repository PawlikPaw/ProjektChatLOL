/**
 * @file main.cpp
 * @brief Wielowątkowe obliczanie przybliżonej wartości liczby PI metodą całkowania numerycznego.
 *
 * Program oblicza całkę oznaczoną metodą prostokątów (reguła punktu środkowego):
 * \f[
 *   \pi = \int_{0}^{1} \frac{4}{1 + x^2}\,dx
 * \f]
 *
 * Obsługuje uruchamianie z argumentami wiersza poleceń oraz tryb interaktywny.
 * Zrównoleglenie realizowane jest za pomocą biblioteki standardowej `<thread>`
 * (POSIX threads na systemach zgodnych z POSIX) oraz wyrażeń lambda.
 *
 * @date 2026-12-21
 */

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

/**
 * @brief Prosta osłona RAII zapewniająca poprawne zakończenie (join) wszystkich wątków.
 *
 * W przypadku wystąpienia wyjątku podczas tworzenia kolejnych wątków destruktor
 * dołącza wszystkie już uruchomione wątki, zapobiegając wywołaniu std::terminate().
 */
class ThreadGuard {
public:
    /**
     * @brief Tworzy strażnika dla przekazanego wektora wątków.
     * @param threads Referencja do wektora zarządzanych wątków.
     */
    explicit ThreadGuard(std::vector<std::thread>& threads) noexcept
        : threads_(threads) {}

    ThreadGuard(const ThreadGuard&) = delete;
    ThreadGuard& operator=(const ThreadGuard&) = delete;

    /**
     * @brief Dołącza wszystkie wątki pozostające w stanie joinable.
     */
    ~ThreadGuard() {
        for (auto& th : threads_) {
            if (th.joinable()) {
                th.join();
            }
        }
    }

private:
    std::vector<std::thread>& threads_; ///< Referencja do wektora wątków.
};

/**
 * @brief Funkcja podcałkowa f(x) = 4 / (1 + x^2).
 *
 * Jej całka oznaczona na przedziale [0, 1] jest równa liczbie PI.
 *
 * @param x Argument funkcji z przedziału [0, 1].
 * @return Wartość funkcji w punkcie x.
 */
inline double f(double x) noexcept {
    return 4.0 / (1.0 + x * x);
}

/**
 * @brief Parsuje napis na dodatnią liczbę całkowitą typu std::uint64_t.
 *
 * Odrzuca wartości ujemne, puste, nienumeryczne (np. "12abc") oraz zero.
 *
 * @param text Tekst do sparsowania.
 * @param param_name Nazwa parametru używana w komunikacie błędu.
 * @return Dodatnia liczba całkowita.
 * @throws std::invalid_argument Gdy tekst nie zawiera poprawnej dodatniej liczby całkowitej.
 * @throws std::out_of_range Gdy wartość przekracza zakres std::uint64_t.
 */
std::uint64_t parse_positive_uint64(const std::string& text,
                                    const std::string& param_name) {
    if (text.empty()) {
        throw std::invalid_argument("Parametr \"" + param_name + "\" nie moze byc pusty.");
    }

    for (const char ch : text) {
        if (ch < '0' || ch > '9') {
            throw std::invalid_argument(
                "Parametr \"" + param_name + "\" musi skladac sie wylacznie z cyfr.");
        }
    }

    std::size_t processed = 0;
    const std::uint64_t value = std::stoull(text, &processed);

    if (processed != text.size() || value == 0) {
        throw std::invalid_argument(
            "Parametr \"" + param_name + "\" musi byc liczba calkowita wieksza od 0.");
    }

    return value;
}

/**
 * @brief Parsuje napis na dodatnią liczbę całkowitą typu unsigned int.
 *
 * @param text Tekst do sparsowania.
 * @param param_name Nazwa parametru używana w komunikacie błędu.
 * @return Dodatnia liczba typu unsigned int.
 * @throws std::invalid_argument Gdy tekst nie jest poprawną dodatnią liczbą całkowitą.
 * @throws std::out_of_range Gdy wartość przekracza zakres unsigned int.
 */
unsigned int parse_positive_uint(const std::string& text,
                                 const std::string& param_name) {
    const std::uint64_t value = parse_positive_uint64(text, param_name);
    if (value > std::numeric_limits<unsigned int>::max()) {
        throw std::out_of_range(
            "Parametr \"" + param_name + "\" przekracza zakres unsigned int.");
    }
    return static_cast<unsigned int>(value);
}

/**
 * @brief Pobiera parametry obliczeń interaktywnie ze standardowego wejścia.
 *
 * @param num_intervals Zmienna docelowa dla liczby podziałów przedziału.
 * @param num_threads Zmienna docelowa dla liczby wątków.
 * @throws std::invalid_argument Gdy odczyt lub walidacja danych nie powiedzie się.
 * @throws std::out_of_range Gdy podana wartość wykracza poza zakres typu docelowego.
 */
void read_interactively(std::uint64_t& num_intervals,
                        unsigned int& num_threads) {
    std::string intervals_input;
    std::string threads_input;

    std::cout << "Podaj liczbe podzialow przedzialu [0, 1] (np. 100000000): ";
    if (!(std::cin >> intervals_input)) {
        throw std::invalid_argument("Nie udalo sie odczytac liczby podzialow.");
    }

    std::cout << "Podaj liczbe watkow (np. 1-50): ";
    if (!(std::cin >> threads_input)) {
        throw std::invalid_argument("Nie udalo sie odczytac liczby watkow.");
    }

    num_intervals = parse_positive_uint64(intervals_input, "liczba podzialow");
    num_threads = parse_positive_uint(threads_input, "liczba watkow");
}

/**
 * @brief Oblicza przybliżenie liczby PI wielowątkową metodą prostokątów.
 *
 * Każdy wątek otrzymuje rozłączny zakres indeksów [start, end) i gromadzi
 * sumę wartości funkcji w zmiennej lokalnej `local_sum`. Brak współdzielonego
 * akumulatora eliminuje wyścigi danych i narzut synchronizacji w pętli.
 * Zapis do wektora `partial_sums` następuje wyłącznie raz po zakończeniu pętli.
 *
 * @param num_intervals Liczba podziałów przedziału [0, 1] (musi być > 0).
 * @param num_threads Żądana liczba wątków (musi być > 0).
 * @return Przybliżona wartość liczby PI.
 * @throws std::invalid_argument Gdy liczba podziałów lub wątków wynosi 0.
 * @throws std::system_error Gdy system operacyjny odmówi utworzenia kolejnego wątku.
 */
double calculate_pi(std::uint64_t num_intervals, unsigned int num_threads) {
    if (num_intervals == 0 || num_threads == 0) {
        throw std::invalid_argument(
            "Liczba podzialow i liczba watkow musza byc wieksze od 0.");
    }

    const unsigned int actual_threads = static_cast<unsigned int>(
        std::min<std::uint64_t>(num_threads, num_intervals));

    const double step = 1.0 / static_cast<double>(num_intervals);
    const std::uint64_t chunk_size = num_intervals / actual_threads;
    const std::uint64_t remainder = num_intervals % actual_threads;

    std::vector<double> partial_sums(actual_threads, 0.0);
    std::vector<std::thread> threads;
    threads.reserve(actual_threads);

    {
        // Strażnik gwarantuje wykonanie join() dla wszystkich wątków przy wyjściu z bloku.
        ThreadGuard guard(threads);

        std::uint64_t current_start = 0;

        for (unsigned int t = 0; t < actual_threads; ++t) {
            const std::uint64_t extra =
                (static_cast<std::uint64_t>(t) < remainder) ? 1ULL : 0ULL;
            const std::uint64_t current_end = current_start + chunk_size + extra;

            threads.emplace_back(
                [&partial_sums, t, current_start, current_end, step]() {
                    double local_sum = 0.0;

                    for (std::uint64_t i = current_start; i < current_end; ++i) {
                        const double x = (static_cast<double>(i) + 0.5) * step;
                        local_sum += f(x);
                    }

                    partial_sums[t] = local_sum;
                });

            current_start = current_end;
        }
    }

    const double total_sum =
        std::accumulate(partial_sums.begin(), partial_sums.end(), 0.0);

    return total_sum * step;
}

/**
 * @brief Punkt wejścia programu.
 *
 * Obsługiwane tryby wywołania:
 * - Interaktywny: `./pi_calc`
 * - Argumenty CLI: `./pi_calc <liczba_podzialow> <liczba_watkow>`
 *
 * @param argc Liczba argumentów linii poleceń.
 * @param argv Tablica argumentów linii poleceń.
 * @return 0 w przypadku sukcesu, 1 w przypadku błędu.
 */
int main(int argc, char* argv[]) {
    try {
        std::uint64_t num_intervals = 0;
        unsigned int num_threads = 0;

        if (argc == 1) {
            read_interactively(num_intervals, num_threads);
        } else if (argc == 3) {
            num_intervals = parse_positive_uint64(argv[1], "liczba podzialow");
            num_threads = parse_positive_uint(argv[2], "liczba watkow");
        } else {
            throw std::invalid_argument(
                "Uzycie: ./pi_calc <liczba_podzialow> <liczba_watkow>");
        }

        const unsigned int used_threads = static_cast<unsigned int>(
            std::min<std::uint64_t>(num_threads, num_intervals));

        const auto start_time = std::chrono::steady_clock::now();
        const double pi = calculate_pi(num_intervals, num_threads);
        const auto end_time = std::chrono::steady_clock::now();

        const std::chrono::duration<double> elapsed = end_time - start_time;

        std::cout << "\nParametry obliczen:\n";
        std::cout << "  Liczba podzialow: " << num_intervals << '\n';
        std::cout << "  Liczba watkow:    " << used_threads << '\n';

        std::cout << std::fixed << std::setprecision(15);
        std::cout << "\nWynik:\n";
        std::cout << "  PI = " << pi << '\n';

        std::cout << std::setprecision(6);
        std::cout << "  Czas obliczen: " << elapsed.count() << " s\n";

        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Blad: " << e.what() << '\n';
        return 1;
    }
}