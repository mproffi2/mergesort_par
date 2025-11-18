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
  for (size_t  i=0; i< n; ++i) {
    arr[i] = rand();
  }
}
  
void checkMergeSortResult (std::vector<int>& arr, size_t n) {
  bool ok = true;
  for (size_t  i=1; i<n; ++i)
    if (arr[i]< arr[i-1])
      ok = false;
  if(!ok)
    std::cerr<<"notok"<<std::endl;
}

void merge(int * arr, size_t  l, size_t  mid, size_t r, int* temp) {

#if DEBUG
  std::cout<<l<<" "<<mid<<" "<<r<<std::endl;
#endif

  // short circuits
  if (l == r) return;
  if (r-l == 1) {
    if (arr[l] > arr[r]) {
      size_t temp = arr[l];
      arr[l] = arr[r];
      arr[r] = temp;
    }
    return;
  }

  size_t i, j, k;
  size_t n = mid - l;
  
  // init temp arrays
  for (i=0; i<n; ++i)
    temp[i] = arr[l+i];

  i = 0;    // temp left half
  j = mid;  // right half
  k = l;    // write to 

  // merge
  while (i<n && j<=r) {
     if (temp[i] <= arr[j] ) {
       arr[k++] = temp[i++];
     } else {
       arr[k++] = arr[j++];
     }
  }

  // exhaust temp 
  while (i<n) {
    arr[k++] = temp[i++];
  }
}

void mergesort(int * arr, size_t l, size_t r, int* temp) {
  if (l < r) {
    size_t mid = (l+r)/2;
    mergesort(arr, l, mid, temp);
    mergesort(arr, mid+1, r, temp);
    merge(arr, l, mid+1, r, temp);
  }
}

/* -----------------------------------------------------------------------
   PARALLEL MERGESORT IMPLEMENTATION USING TASKSTART / TASKWAIT 
   ----------------------------------------------------------------------- */

// *** ADDED: task cutoff to avoid creating too many tiny tasks ***
static const size_t TASK_CUTOFF = 2048; // tweak this for perf on your machine

// *** ADDED: fixed parallel version — each task gets its own temp buffer to avoid races ***
void mergesort_par(int * arr, size_t l, size_t r, int* temp_parent) {
  if (l < r) {

    size_t len = r - l + 1;

    // If range is small, do sequential to avoid task overhead
    if (len <= TASK_CUTOFF) { // *** ADDED: small-range cutoff ***
      mergesort(arr, l, r, temp_parent); // reuse parent temp for small ranges
      return;
    }

    size_t mid = (l+r)/2;

    // *** ADDED: allocate PRIVATE temp buffers per task to avoid data races ***
    // left segment length = mid - l + 1
    size_t left_len = mid - l + 1;
    // right segment length = r - (mid+1) + 1 = r - mid
    size_t right_len = r - mid;

    int *temp_left  = new int[left_len];   // *** ADDED ***
    int *temp_right = new int[right_len];  // *** ADDED ***

    // recursive tasks - use per-task temps
    taskstart([&](){ mergesort_par(arr, l, mid, temp_left); });      // *** ADDED ***
    taskstart([&](){ mergesort_par(arr, mid+1, r, temp_right); });    // *** ADDED ***

    taskwait(); // wait for both halves  // *** ADDED ***

    // merge into parent buffer (safe - parent buffer not used by children)
    merge(arr, l, mid+1, r, temp_parent);

    // *** ADDED: free per-task buffers to avoid leaks ***
    delete[] temp_left;
    delete[] temp_right;
  }
}

/* -----------------------------------------------------------------------
   MAIN
   ----------------------------------------------------------------------- */

int main (int argc, char* argv[]) {
  if (argc < 3) {
    std::cerr<<"Usage: "<<argv[0]<<" <n> <seq|par>"<<std::endl;
    return -1;
  }
  
  // command line parameter
  size_t n = atol(argv[1]);
  std::string mode = argv[2];   // *** ADDED: read mode ***

  if (n == 0) {
    std::cerr<<"n must be > 0"<<std::endl;
    return -1;
  }

  // get arr data
  std::vector<int> arr (n);
  generateMergeSortData (arr, n);

#if DEBUG
  for (size_t i=0; i<n; ++i) 
    std::cout<<arr[i]<<" ";
  std::cout<<std::endl;
#endif

  std::vector<int> temp (n);

  // *** ADDED: timing start ***
  std::chrono::time_point<std::chrono::system_clock> start = std::chrono::system_clock::now();

  /* -----------------------------------------------------------------------
     run sequential
     ----------------------------------------------------------------------- */
  if (mode == "seq") {

    mergesort(&(arr[0]), 0, n-1, &(temp[0]));   // (original call)

  }

  /* -----------------------------------------------------------------------
     run parallel
     ----------------------------------------------------------------------- */
  else if (mode == "par") {

    // use 4 threads, required by tasking interface
    doinparallel([&](){                              // *** ADDED: start parallel region with 4 threads ***
      mergesort_par(&(arr[0]), 0, n-1, &(temp[0]));  // *** ADDED: call fixed parallel mergesort, parent temp passed ***
    }, 4);                                           // *** ADDED ***

  }

  else {
    std::cerr<<"Mode must be 'seq' or 'par'"<<std::endl;
    return -1;
  }

  // *** ADDED: timing end ***
  std::chrono::time_point<std::chrono::system_clock> end = std::chrono::system_clock::now();
  std::chrono::duration<double> elapsed_seconds = end-start;

  // display time to cerr
  std::cerr<<elapsed_seconds.count()<<std::endl;

  checkMergeSortResult (arr, n);

#if DEBUG
  for (size_t i=0; i<n; ++i) 
    std::cout<<arr[i]<<" ";
  std::cout<<std::endl;
#endif

  return 0;
}