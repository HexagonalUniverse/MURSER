/**
 *  @file       <MURSER/opt.hpp>
 *  @brief      Optimization framework.
 *  @details    Work in progress...
 *  @date       Created:        September 2026
 *  @author     @HexagonalUniverse
 */

#pragma once

#include <hsched.h>
#include <stdexcept>


namespace hopt {


/*
 *
 *  Constructive heuristics
 *
 */

/**
 *  @brief  Abstract. A solution's constructive method.
 */
template <typename Instance, typename Solution, typename TypeRNG>
struct Constructive {
    virtual Solution construct(const Instance & instance) = 0;
    virtual Solution operator()(const Instance & instance) final { return construct(instance); };
    virtual ~Constructive(void) = default;
};


/**
 *  @brief  Abstract. Solution constructor that selects randomly one of the constructor types.
 */
template <typename Instance, typename Solution, typename TypeRNG, typename ... OpTypes>
struct WeightedConstructive : public Constructive<Instance, Solution, TypeRNG> {
public:
    // aliases...
    using Operator = Constructive<Instance, Solution, TypeRNG>;

    static constexpr uint32_t types_count = sizeof ... (OpTypes);

    std::tuple<OpTypes ...> types_; // The constructors.
    std::array<Operator *, types_count> types_ref_; // Their reference... For dynamic dispatch...

    Operator * get_type_(uint32_t index)
    {
        return types_ref_[index];
    }


    TypeRNG * const rng;

    /** Random selector for the operator type. */
    hsched::WeightedRandomIndex<float, uint32_t> weighted_decision;


public:
    template<typename ... Weights>
    requires (sizeof ... (Weights) == types_count)
    explicit WeightedConstructive(TypeRNG & rng_, Weights ... weights) : // @TODO noexcept
        // essentially, creating the reference to the @ref structures_ref of the types on the @ref structures.
        // no need to pay attention to this machinery...
        types_ref_{ []( auto & ... s ) {
            return std::array<Operator *, sizeof...(OpTypes)>{
                dynamic_cast<Operator *>(&s)...
            };
        }(std::get<OpTypes>(types_)... )},

        rng(&rng_),
        weighted_decision({weights ...})
    {
        // setting the RNG to all structures...
        std::apply([this](auto & ... operation) {
            (operation.set_rng(* rng), ...);
        }, types_);


        //weighted_decision.set({weights...});
        //static_assert(sizeof...(weights) == weighted_decision.probabilities().size());

        if (sizeof...(weights) != weighted_decision.probabilities().size()) {
            throw std::runtime_error("vtmnc");
        }
    }

    virtual ~WeightedConstructive(void) = default;

    virtual Solution construct(const Instance & instance) override
    {
        const uint32_t index = weighted_decision(* rng);

        return get_type_(index)->construct(instance);
    }
};






/*
 *
 *  Neighborhood
 *
 */

/**
 *  @brief      Abstract structure. A neighborhood structure.
 *  @details    Defines @ref transit to transition a solution to another.
 *              Deterministic by default.
 */
template <typename Solution>
struct NeighborhoodStructure {
    explicit NeighborhoodStructure(void) noexcept = default;

    virtual bool transit(Solution &) = 0;
    virtual bool operator()(Solution & solution) final { return transit(solution); };
    virtual ~NeighborhoodStructure(void) = default;
};


/**
 *  @brief      @ref NeighborhoodStructure, but possibly non-deterministic.
 */
template <typename Solution, typename TypeRNG>
struct NonDeterministic_NHS : public NeighborhoodStructure<Solution> {
    //TypeRNG * rng = nullptr;
    TypeRNG & rng;

    explicit NonDeterministic_NHS(TypeRNG & rng_) noexcept : NeighborhoodStructure<Solution>(), rng(rng_)
    {
        //rng = &rng_;
    }
};


/**
 *  @brief  Defines a local search mechanism.
 */
template <typename Instance, typename Solution, typename TypeRNG>
struct LocalSearch {
    /**
     *  @brief      Searches for a solution from a given one.
     *  @return     The new solution.
     */
    virtual Solution search(const Instance & instance, const Solution & solution) = 0;

    virtual Solution operator()(const Instance & instance, const Solution & solution) final {
        return search(instance, solution);
    };

    virtual ~LocalSearch(void) = default;
};



}
