#ifndef OMP_TASKING_HPP
#define OMP_TASKING_HPP

#include <omp.h>
#include <functional>   

namespace tasking {

inline void taskstart(const std::function<void()>& fn) {
    #pragma omp task
    fn();
}

inline void taskwait() {
    #pragma omp taskwait
}

inline void doinparallel(const std::function<void()>& fn, int threads) {
    #pragma omp parallel num_threads(threads)
    {
        #pragma omp single nowait
        fn();
    }
}

}

#endif