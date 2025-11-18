#include <omp.h>
#include <stdio.h>
#include <iostream>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <vector>
#include <string>   // *** ADDED: for reading "seq" / "par" mode string ***

// include tasking interface
#include "omp_tasking.hpp"   // *** ADDED: include tasking system header ***
using namespace tasking;     // *** ADDED: use tasking namespace ***

#define DEBUG 0

void generateMergeSortData (std::vector<int>& arr, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        arr[i] = rand();
    }
}

void checkMergeSortResult (std::vector<int>& arr, size_t n) {
    bool ok = true;
    for (size_t i = 1; i < n; ++i)
        if (arr[i] < arr[i-1])
            ok = false;
    if (!ok)
        std::cerr << "notok" << std::endl;
}

void merge(int * arr, size_t l, size_t mid, size_t r, int* temp) {

#if DEBUG
    std::cout << l << " " << mid << " " << r << std::endl;
#endif

    // short circuits
    if (l == r) return;
    if (r-l == 1) {
        if (arr[l] > arr[r]) {
            size_t tempVal = arr[l];
            arr[l] = arr[r];
            arr[r] = tempVal;
        }
        return;
    }

    size_t i, j, k;
    size_t n = mid - l;

    // init temp arrays
    for (i = 0; i < n; ++i)
        temp[i] = arr[l + i];

    i = 0;    // temp left half
    j = mid;  // right half
    k = l;    // write to

    // merge
    while (i < n && j <= r) {
        if (temp[i] <= arr[j]) {
            arr[k++] = temp[i++];
        } else {
            arr[k++] = arr[j++];
        }
    }

    // exhaust temp
    while (i < n) {
        arr[k++] = temp[i++];
    }
}

void mergesort(int * arr, size_t l, size_t r, int* temp) {
    if (l < r) {
        size_t mid = (l + r) / 2;
        mergesort(arr, l, mid, temp);
        mergesort(arr, mid + 1, r, temp);
        merge(arr, l, mid + 1, r, temp);
    }
}

/* -----------------------------------------------------------------------
   PARALLEL MERGESORT IMPLEMENTATION USING TASKSTART / TASKWAIT
   WITH MINIMUM CHUNK SIZE
   ----------------------------------------------------------------------- */

// *** ADDED: parallel version of mergesort using taskstart/taskwait with threshold ***
void mergesort_par(int * arr, size_t l, size_t r, int* temp, size_t min_chunk) {
    if (l < r) {
        // threshold: if segment is small, do sequentially
        if ((r - l + 1) <= min_chunk) {
            mergesort(arr, l, r, temp);
            return;
        }

        size_t mid = (l + r) / 2;

        // recursive tasks
        taskstart([&](){ mergesort_par(arr, l, mid, temp, min_chunk); });   // *** ADDED ***
        taskstart([&](){ mergesort_par(arr, mid + 1, r, temp, min_chunk); }); // *** ADDED ***

        taskwait(); // wait for both halves  // *** ADDED ***

        merge(arr, l, mid + 1, r, temp);
    }
}

/* -----------------------------------------------------------------------
   MAIN
   ----------------------------------------------------------------------- */

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: " << argv[0] << " <n> <seq|par> [threads]" << std::endl;
        return -1;
    }

    // command line parameter
    size_t n = atol(argv[1]);
    std::string mode = argv[2];   // *** ADDED: read mode ***

    int num_threads = 4;          // default threads
    if (argc >= 4) {
        num_threads = atoi(argv[3]);   // *** ADDED: allow custom thread count ***
    }

    if (n == 0) {
        std::cerr << "n must be > 0" << std::endl;
        return -1;
    }

    // get arr data
    std::vector<int> arr(n);
    generateMergeSortData(arr, n);

#if DEBUG
    for (size_t i = 0; i < n; ++i)
        std::cout << arr[i] << " ";
    std::cout << std::endl;
#endif

    std::vector<int> temp(n);

    // *** ADDED: timing start ***
    std::chrono::time_point<std::chrono::system_clock> start = std::chrono::system_clock::now();

    /* -----------------------------------------------------------------------
       run sequential
       ----------------------------------------------------------------------- */
    if (mode == "seq") {
        mergesort(&(arr[0]), 0, n - 1, &(temp[0]));   // (original call)
    }

    /* -----------------------------------------------------------------------
       run parallel
       ----------------------------------------------------------------------- */
    else if (mode == "par") {
        // use num_threads, required by tasking interface
        doinparallel([&](){                              // *** ADDED ***
            size_t min_chunk = 100000;                  // *** ADDED: threshold for sequential work ***
            mergesort_par(&(arr[0]), 0, n - 1, &(temp[0]), min_chunk);  // *** ADDED ***
        }, num_threads);                                // *** ADDED ***
    }

    else {
        std::cerr << "Mode must be 'seq' or 'par'" << std::endl;
        return -1;
    }

    // *** ADDED: timing end ***
    std::chrono::time_point<std::chrono::system_clock> end = std::chrono::system_clock::now();
    std::chrono::duration<double> elapsed_seconds = end - start;

    // display time to cerr
    std::cerr << elapsed_seconds.count() << std::endl;

    checkMergeSortResult(arr, n);

#if DEBUG
    for (size_t i = 0; i < n; ++i)
        std::cout << arr[i] << " ";
    std::cout << std::endl;
#endif

    return 0;
}