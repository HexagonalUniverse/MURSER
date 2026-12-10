/**
 *  @file       <PTAPI/ExecTime.hpp>
 *  @brief      ...
 *  @details    ...
 *
 *  @copyright
 *  Copyright (c) @JavaCaeLa
 *
 *  This file is licensed under the Creative Commons
 *  Attribution-NonCommercial (CC BY-NC) license.
 *
 *  @author @JavaCaeLa
 *  @see    https://github.com/JavaCaeLa
 *
 *
 *  -------------------------
 *  @section    Modifications
 *
 *  This src. file has been modified from the original version, at https://github.com/ALBA-CODES/PTAPI.
 *  Changes include:
 *      - Addition of namespaces;
 *      - Minor re-structuring;
 *      - Minor documentation.
 *
 *  @date   August 2026.
 *  @author @HexagonalUniverse
 */

#pragma once

#include <chrono>
#include <iostream>
#include <string>
#include <fstream>

namespace PTAPI {

class ExecTime {
private:
    // steady: wsl's wall clock jumps.
    //std::chrono::high_resolution_clock::time_point start;
    std::chrono::steady_clock::time_point start;
    //const std::chrono::steady_clock::time_point start2;

public:
    //explicit ExecTime(void) : start(std::chrono::high_resolution_clock::now())
    explicit ExecTime(void) : start(std::chrono::steady_clock::now())
    {

    }

    inline void print_time(void)
    {
        //const auto duration = std::chrono::high_resolution_clock::now() - start;
        const auto duration = std::chrono::steady_clock::now() - start;
        std::cout << std::chrono::duration_cast<std::chrono::milliseconds>(duration).count() << " ms\n";
    }

    inline uint32_t get_time_ms(void) noexcept
    {
        //const auto duration = std::chrono::high_resolution_clock::now() - start;
        const auto duration = std::chrono::steady_clock::now() - start;
        return (uint32_t) std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
    }

    inline uint64_t get_time_us(void) noexcept
    {
        //const auto duration = std::chrono::high_resolution_clock::now() - start;
        const auto duration = std::chrono::steady_clock::now() - start;
        return std::chrono::duration_cast<std::chrono::microseconds>(duration).count();
    }

    ~ExecTime(void) = default;
};


}