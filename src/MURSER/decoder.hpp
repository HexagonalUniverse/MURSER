/**
 *  @file       <MURSER/decoder.hpp>
 *  @brief		MURSER's solution decoder, which builds, changes and evaluates @ref Schedule. Defined in <decoder.cpp>.
 *  @date       November 2026.
 *  @author     @HexagonalUniverse
 **/

#pragma once

#include "murser.hpp"


namespace MURSER {


/**
 *  @brief      Solution decoder.
 *  @details    Builds, changes and evaluates schedules against its instance.
 */
typedef class MURSER_ScheduleDecoder {
    const MURSER_Instance * instance = nullptr; /**< Schedule's instance. */

    /**
     *  @brief      Updates the active auxiliary term's aggregate when only the machines `machine_id_1` and `machine_id_2` changed. Called after @ref update_makespan_.
     *  @param      completion_time_1, completion_time_2    Their completion times before the change.
     *  @param      idle_time_1, idle_time_2                Their idle times before the change.
     *  @param      makespan                                The makespan before the change.
     */
    void update_aggregates_(Schedule & schedule, MachineID machine_id_1, Time completion_time_1, Time idle_time_1,
                            MachineID machine_id_2, Time completion_time_2, Time idle_time_2, Time makespan) const;

    /** Ratio, feasibility and evaluation, out of the schedule's makespan and resource consumption. */
    void evaluate_(Schedule & schedule) const;

    /**
     *  @brief      Updates the makespan, and the machines at it on count, when only the machines `machine_id_1` and `machine_id_2` changed.
     *  @param      completion_time_1, completion_time_2    Their completion times before the change.
     */
    void update_makespan_(Schedule & schedule, MachineID machine_id_1, Time completion_time_1, MachineID machine_id_2, Time completion_time_2) const;


public:
    /**
     *  +
     */
    explicit MURSER_ScheduleDecoder(const MURSER_Instance & instance_);

    inline const MURSER_Instance & get_instance(void) const noexcept { return * instance; }

    /** Empties the schedule, leaving every machine with no job, and decodes it. */
    void init(Schedule & schedule) const;

    /**
     *  @brief      Full decoding, from scratch. T \in Theta(n + m).
     *  @returns    If feasible.
     */
    bool decode(Schedule & schedule) const;

    /**
     *  @brief      Inserts the job on the machine at `at`, or at its tail if `UINT32_MAX`, then delta-evaluates.
     *  @details    T \in O( | seq(machine) | + m ).
     */
    void insert(Schedule & schedule, MachineID machine_id, JobID job_id, uint32_t at = UINT32_MAX) const;


    /*
     *  Neighborhood structures
     */

    /**
     *  @brief      NHS realloc move on the solution, then delta-evaluates it.
     *  @details    Moves the job at (`from`, `from_index`) to the machine `to`, so that it ends at `to_index`.
     *              T \in O( | seq(from) | + | seq(to) | + m).
     */
    void reallocate(Schedule & schedule, MachineID from, uint32_t from_index, MachineID to, uint32_t to_index) const;

    /** NHS swap move on the solution, done as two reallocations. */
    void swap(Schedule & schedule, MachineID machine_id_1, MachineID machine_id_2, uint32_t job_index_1, uint32_t job_index_2) const;


    /*
     *  Reading
     */

    /** The problem's objective, apart from any search-only term.
     *  What a run is scored by. */
    double objective(const Schedule & schedule) const noexcept;

    /** The machine's stats for printing... */
    MachineStatistics stats(const Schedule & schedule, MachineID machine_id) const;

} ScheduleDecoder;


}
