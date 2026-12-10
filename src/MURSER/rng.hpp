/** @file       <MURSER/rng.hpp>
 *  @brief		Defines the Random Number Generator used internally.
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/

#pragma once

#if ! defined(__cplusplus)
#error "This is a C++ header file"

#endif


#include <hsched.h>
#include <random>
#include <mutex>


namespace hsched {

/**
 *  Random Number Generator abstraction.
 *  Not thread-safe, so each thread (replica) must own its own instance.
 */
typedef struct RNG {
    /** ... */
    std::mt19937 rng_;

    /** RNG's seed. */
    uint32_t seed;

    /** ... */
    std::uniform_int_distribution<uint32_t> uint32_dist;

    /** Uniform real in [0, 1). */
    std::uniform_real_distribution<double> real_dist;


    explicit RNG(uint32_t seed_) : rng_(seed_)
    {
        seed = seed_;
    }

    inline uint32_t uint32(void)
    {
        return uint32_dist(rng_);
    }

    /** Uniform real in [0, 1). */
    inline double uniform(void)
    {
        return real_dist(rng_);
    }

    void set_seed(uint32_t seed_)
    {
        seed = seed_;
        rng_.seed(seed);
    }

} RNG;


/**
 *  @brief  Random index generator from a collection of weights.
 *  @tparam WeightType  Numerical type of the weight.
 *  @tparam IndexType   Index type to be returned.
 */
template<typename WeightType, typename IndexType>
class WeightedRandomIndex
{
private:
    std::discrete_distribution<IndexType> dist_;


public:
    /**
     *  @brief  Constructs a weighted random index generator from a range of weights.
     *  @param  begin  Iterator to the first weight.
     *  @param  end    Iterator past the last weight.
     */
    template<typename Iterator> explicit
    WeightedRandomIndex(Iterator begin, Iterator end) :
        dist_(begin, end)
    {

    }

    explicit WeightedRandomIndex(std::initializer_list<WeightType> weights) :
        WeightedRandomIndex(weights.begin(), weights.end())
    {

    }

    template<typename ... Weights>
    requires (std::convertible_to<Weights, WeightType> && ...)
    explicit WeightedRandomIndex(Weights ... weights) :
        WeightedRandomIndex(std::initializer_list<WeightType>{ weights ... })
    {

    }

    //virtual ~WeightedRandomIndex(void) = default;


    /**
     *  @brief  Reset the generator's weights.
     */
    template<typename Iterator>
    inline void set(Iterator begin, Iterator end)
    {
        dist_.param(
            { begin, end }
        );
    }

    /**
     *  @brief  Reset the generator's weights.
     */
    inline void set(std::initializer_list<WeightType> weights)
    {
        return set(weights.begin(), weights.end());
    }

    /**
     *  @brief      Generates a random index according to the current weights.
     *  @param rng  Random number generator used for sampling.
     *  @return     A randomly selected index.
     */
    template <typename RNG_Type>
    inline IndexType operator()(RNG_Type & rng)
    {
        return dist_(rng.rng_);
    }

    /**
     *  @brief          Same as @ref operator(), but holding `mutex` while sampling.
     *                  For when this generator is shared among threads (each with its own `rng`).
     *  @param rng      Random number generator used for sampling.
     *  @param mutex    Guards this generator.
     *  @return         A randomly selected index.
     */
    template <typename RNG_Type>
    inline IndexType locked(RNG_Type & rng, std::mutex & mutex)
    {
        std::lock_guard<std::mutex> lock(mutex);
        return dist_(rng.rng_);
    }

    std::vector<double> probabilities(void) const
    {
        return dist_.probabilities();
    }
};


/**
 *
 * @tparam WeightType
 * @tparam IndexType
 */
template<typename WeightType, typename IndexType>
class ExponentialDecayRandomIndex
{
private:
    std::discrete_distribution<IndexType> dist_;


public:
    explicit ExponentialDecayRandomIndex(IndexType weight_count, WeightType start, WeightType decay)
    {
        std::vector<WeightType> weights(weight_count, WeightType(0));

        WeightType weight = start;

        for (IndexType weight_index = 0; weight_index < weight_count; ++ weight_index)
        {
            weights.push_back(weight);
            weight *= decay;
        }

        dist_ = std::discrete_distribution<IndexType>(
            weights.begin(),
            weights.end()
        );
    }

    inline IndexType operator()(RNG & rng) noexcept
    {
        return dist_(rng.rng_);
    }

    std::vector<double> probabilities(void) const noexcept
    {
        return dist_.probabilities();
    }
};


}
