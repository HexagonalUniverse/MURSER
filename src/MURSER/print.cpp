/**
 *  @file       <MURSER/print.cpp>
 *  @brief		Handles printing and presentation of the problem.
 *  @date       September 2026.
 *  @author     @HexagonalUniverse
 **/

#include "murser-problem.hpp"
using namespace MURSER;


static inline constexpr uint32_t magnitude_(uint32_t n)
{
    if (n == 0u) {
        return  1u;
    }

    const double n_log10 = log10((double) n);
    return 1u + (uint32_t) n_log10;
}


int Schedule::snprint(const MURSER_Instance & instance, char * buffer, size_t max_count, bool compact, bool escape) const
{
    if (buffer == NULL) {
        return - 1;
    }
    else if (max_count == 0u) {
        return - 2;
    }


    const uint32_t machine_qtt_magnitude = magnitude_(instance.machine_qtt);
    const uint32_t job_qtt_magnitude = magnitude_(instance.job_qtt);
    const uint32_t ct_magnitude = magnitude_(makespan);
    const uint32_t resc_magnitude = magnitude_(resource_consumption);

    char job_fmt[32] = { 0 }; snprintf(job_fmt, sizeof(job_fmt) - 1u, "%%0%uu", job_qtt_magnitude);
    char machine_fmt[32] = { 0 }; snprintf(machine_fmt, sizeof(machine_fmt) - 1u, "%%0%uu", machine_qtt_magnitude);
    char ct_fmt[32] = { 0 }; snprintf(ct_fmt, sizeof(ct_fmt) - 1u, "%%0%uu", ct_magnitude);
    char resc_fmt[32] = { 0 }; snprintf(resc_fmt, sizeof(resc_fmt) - 1u, "%%0%uu", resc_magnitude);
    char fmt_buffer[256] = { 0 };


    char * string_ptr = buffer;
    size_t possible_size = max_count - 1;
    int rc = 0;

#define INTEGRATE()                         \
    if ((rc <= 0) || ((size_t) rc >= possible_size)) { \
        return - 3;                         \
    }                                       \
                                            \
    possible_size -= (size_t) rc;           \
    string_ptr += rc;


    if (escape) {
        rc = snprintf(string_ptr, possible_size, "Schedule " HLOG_FMT_UID " cost: " HLOG_FMT_UINT " [T], waste: " HLOG_FMT_UINT " [R] (eval: " HLOG_FMT_DOUBLE "). Sequences: ",
            (size_t) solution_id,
            makespan, (uint32_t) resource_consumption,
            (double) evalSol);

    } else {
        rc = snprintf(string_ptr, possible_size, "Schedule " "ID:#%zu" " cost: %u [T], waste: %u [R] (eval: %f). Sequences: ",
            (size_t) solution_id,
            makespan, (uint32_t) resource_consumption,
            (double) evalSol);

    }
    INTEGRATE();

    MachineID machine_id = 0u;
    for (const MURSER_MachineProperties & machine : machines) {


        if (compact)
        {   /*
             *  Inline, compact mode
             */

            // @TODO

        }
        else
        {   /*
             *  Multiline
             */

            if (bottleneck_machine == machine_id) {
                rc = snprintf(string_ptr, possible_size, "\n->\tM");

            } else {
                rc = snprintf(string_ptr, possible_size, "\n\tM");

            }

            INTEGRATE();


            if (escape) {
                snprintf(fmt_buffer, sizeof(fmt_buffer),
                    HLOG_FMT_STRING3 " (C = " HLOG_FMT_STRING3 ", U = " HLOG_FMT_STRING3 ", # = " HLOG_FMT_STRING3 " jobs) ",
                    machine_fmt,
                    ct_fmt,
                    resc_fmt,
                    job_fmt);

            } else {
                snprintf(fmt_buffer, sizeof(fmt_buffer),
                       "%s (C = %s, U = %s, # = %s jobs) ",
                     machine_fmt,
                     ct_fmt,
                     resc_fmt,
                     job_fmt);

            }

            rc = snprintf(string_ptr, possible_size, fmt_buffer,
                (uint32_t) machine_id + 1u,
                (uint32_t) machine.completion_time,
                (uint32_t) machine.resource_consumption,
                (uint32_t) machine.allocated);
            INTEGRATE();


            if (! machine.sequence.empty()) {
                rc = snprintf(string_ptr, possible_size, "< ");
                INTEGRATE();

                // printed 1-based, as in li2025.
                for (JobID job_id : machine.sequence) {

                    if (escape) {
                        snprintf(fmt_buffer, sizeof(fmt_buffer), HLOG_FMT_STRING3 " ", job_fmt);
                        rc = snprintf(string_ptr, possible_size, fmt_buffer, job_id + 1u);

                    } else {
                        snprintf(fmt_buffer, sizeof(fmt_buffer),  "%s ", job_fmt);
                        rc = snprintf(string_ptr, possible_size, fmt_buffer, job_id + 1u);

                    }
                    INTEGRATE();
                }

                rc = snprintf(string_ptr, possible_size, ">");
                INTEGRATE();

            } else {
                rc = snprintf(string_ptr, possible_size, "(Empty)");
                INTEGRATE();
            }


        }


        ++ machine_id;
    }

    buffer[max_count - 1] = '\0';
    return 0;
}


int Schedule::write_gantt_tikz(const MURSER_Instance & instance_, const char * filename) const
{   (void) instance_;
    FILE * const latex_file = fopen(filename, "w");
    if (latex_file == NULL) {
        hlog_error("Couldn't open the file " HLOG_FMT_STRING ".", filename);
        return - 1;
    }


    {   // Header.
        fprintf(latex_file,
            "\\documentclass[tikz,border=2pt]{standalone}\n"
            "\\usetikzlibrary{patterns}\n"
            "\\begin{document}\n"
            "\n"
            "\n"
            "%%\n"
            "%%\n"
            "%%\n"
            "\\begin{tikzpicture}\n"
            "\n"
            "%%\n"
            "%%\n"
            "%% (Generated by hsched)\n"
            "%%\n"
            "%%\n");

    }


    /*
     *  Time axis.
     */

    const float axis_from_x = 0.0f;
    const float axis_to_x   = (float) evalSol + 1.0f;
    const float axis_y      = 2.5f;

    const uint32_t u_axis_from_x    = 0u;
    const uint32_t time_tick_max    = (uint32_t) evalSol;

    const float tick_y_low  = 2.45f;
    const float tick_y_high = 2.55f;

    fprintf(latex_file,
    "\n"
        "\n"
        "%%\n"
        "%% Time axis\n"
        "%%\n"
        "\n"
        "\\draw[->] ( %0.2f , %0.2f ) -- ( %0.2f , %0.2f )\n"
        "\tnode[right] { \\( t \\) };\n"
        "\n"
        "\\foreach \\t in { %u , ... , %u } {\n"
        "\t\\draw ( \\t , %0.2f ) -- ( \\t , %0.2f );\n"
        "\t\\node[above] at ( \\t , %0.2f ) { \\small \\( \\t \\) };\n"
        "}\n"
        ,
        axis_from_x, axis_y, axis_to_x, axis_y, u_axis_from_x, time_tick_max,
        tick_y_low, tick_y_high, tick_y_high
        );


    {   //  Release times.

        fprintf(latex_file,
            "\n"
            "\n"
            "%%\n"
            "%% Release times\n"
            "%%\n"
            "\n"
            );

        std::vector<float> ticks_level(time_tick_max + 1, 0.0f);
        float max_level = 0.0f;

        const float base_y_level    = 3.75f;
        const float y_padding       = 0.40f;

        for (JobID job_id = 0u; job_id < instance_.job_qtt; ++ job_id) {

            const float y_level = base_y_level - y_padding * ticks_level[instance_.release_times.at(job_id)];
            ticks_level[instance_.release_times.at(job_id)] += 1.0f;

            if (ticks_level[instance_.release_times.at(job_id)] > max_level) {
                max_level += ticks_level[instance_.release_times.at(job_id)];
            }

            fprintf(latex_file,
                "%% J%u\n"
                "\\node[above] at ( %0.2f , %0.2f ) { \\scriptsize \\( r_{ %u } \\) };\n\n",
                job_id + 1u, (float) instance_.release_times.at(job_id), y_level, job_id + 1u);
        }

        if (0) {
            for (float level = 0.0f; level <= max_level; level += 1.0f) {
                const float guide_y = base_y_level - 0.05f + y_padding * level;

                fprintf(latex_file,
                    "\\draw[dashed, gray!40] ( %0.2f , %0.2f ) -- ( %0.2f , %0.2f );\n",
                    0.0f, guide_y,
                    /* @TODO */ axis_to_x, guide_y);

            }
        }

    }


    {   // Machines.
        fprintf(latex_file,
        "\n"
            "%%\n"
            "%% Machines\n"
            "%%\n"
            "\n");


        for (MachineID machine_id = 0u; machine_id < instance_.machine_qtt; ++ machine_id) {
            const float pos_x       = 0.0f;
            const float pos_y       = 1.5f - 1.0f * (float) machine_id;
            const float bar_height  = 0.8f;

            fprintf(latex_file,
                "\\draw[gray!40] ( %0.2f , %0.2f ) -- ( %0.2f, %0.2f );\n",
                pos_x, pos_y, (float) time_tick_max, pos_y
                );

            const float pos_x2 = - 0.25f;

            fprintf(latex_file,
                "\\node[left] at ( %0.2f , %0.2f ) { \\( M_{ %u } \\)};\n",
                pos_x2, pos_y, machine_id + 1);


            float last_job_finish_time = 0.0f;
            JobID last_job_id = NULL_JOB;

            const float bar_y_min = pos_y - bar_height / 2.0f;
            const float bar_y_max = pos_y + bar_height / 2.0f;

            for (JobID job_id : machines[machine_id].sequence) {
                const float job_start_time  = (float) std::max(last_job_finish_time, (float) instance_.release_times.at(job_id));
                const float setup_time      = (float) instance_.setup(machine_id, last_job_id, job_id);
                const float processing_time = (float) instance_.processing_times.at(job_id).at(machine_id);
                const float job_finish_time = job_start_time + processing_time + setup_time;

                if (setup_time > 0u) {
                    fprintf(latex_file,
                        "%% J%u - Setup\n"
                        "\\draw[pattern=north east lines]\n"
                        "\t( %0.2f , %0.2f ) rectangle ( %0.2f , %0.2f );\n\n",
                        job_id + 1u, job_start_time, bar_y_min, job_start_time + setup_time, bar_y_max);
                }

                fprintf(latex_file,
                    "%% J%u - Processing\n"
                    "\\draw[fill=white!20]\n"
                    "\t( %0.2f , %0.2f ) rectangle ( %0.2f , %0.2f );\n"
                    "\t\\node at ( %0.2f , %0.2f ) { \\( J_{ %u } \\) };\n",
                    job_id + 1u,
                    job_start_time + setup_time, bar_y_min, job_finish_time, bar_y_max,
                    (job_start_time + setup_time + job_finish_time) / 2.0f, pos_y, job_id + 1u);

                last_job_finish_time = job_finish_time;
                last_job_id = job_id;
            }


        }
    }


    {   // Legend.
        // @TODO tem que arredar pra baixo pouco mais
        fprintf(latex_file,
            "\n"
            "%%\n"
            "%% Legend"
            "%%\n"
            "\n"
            "\\begin{scope}[yshift=-1.3cm]\n"
            "\n"
            "\\draw[pattern=north east lines]\n"
            "\t( 0.0 , 0.0 ) rectangle ( 0.6 , 0.2 );\n"
            "\\node[right] at ( 0.6 , 0.2 ) {Preparo};\n"
            "\n"
            "\\draw[fill=white!20]\n"
            "\t( 3.0 , 0.0 ) rectangle ( 3.6 , 0.2 );\n"
            "\\node[right] at ( 3.6 , 0.2 ) {Processamento};\n"
            "\n"
            "\\draw[dashed]\n"
            "\t( 7.5 , 0.2 ) -- ( 8.1 , 0.2 );\n"
            "\\node[right] at ( 8.1 , 0.2 ) {Ociosidade};\n"
            "\n"
            "\\end{scope}");
    }


    {   /*
         *  Footer
         */
        fprintf(latex_file,
        "\\end{tikzpicture}\n\n\n\n"
                "\\end{document}\n");

    }

    fclose(latex_file);
    return 0;
}





/*
 *
 *  SVG
 *
 *      Initially, AI assisted. Adapted from the @ref write_gantt_tikz.
 *      There was necessary a fair bit of SVG knowledge in order to write the generator so...
 *
 */

/**
 *  @brief  Auxiliar structure to serialize the SVG...
 *          The advantage being that separation of state becomes clearer.
 */
struct SVG_Serializer {
    FILE * const stream;

    const MURSER_Instance & instance;
    const Schedule & schedule;


    /*
     * Layout constants
     */

    static constexpr float plot_width = 1400.0f;

    static constexpr float left_margin  = 100.0f;
    static constexpr float right_margin = 30.0f;

    static constexpr float axis_y = 100.0f;

    static constexpr float machine_start_y = 180.0f;
    static constexpr float machine_spacing = 80.0f;
    static constexpr float machine_height  = 48.0f;

    static constexpr float release_base_y = 70.0f;

    static constexpr float legend_gap = 45.0f;
    static constexpr float job_label_min_width = 28.0f;

    /*
     * Scheduling time -> SVG coordinates.
     */

    const float max_time;
    const float time_scale;

    const float schedule_width;
    const float legend_y;
    const float svg_height;

    const float tick_step;


    SVG_Serializer(FILE * const stream_,const Schedule & schedule_, const MURSER_Instance & instance_) :
        stream(stream_),
        instance(instance_),
        schedule(schedule_),

        max_time(
            std::max(
                1.0f,
                (float) schedule_.evalSol)),

        time_scale(plot_width / max_time),

        schedule_width(left_margin + plot_width + right_margin),

        legend_y(machine_start_y + machine_spacing * (float) instance_.machine_qtt + legend_gap),

        svg_height( legend_y + 45.0f),

        tick_step(calculate_tick_step())
    {

    }


    virtual ~SVG_Serializer(void) = default;


    void serialize(void)
    {
        // The SVG header,
        header_();

        // followed by the axis information.
        axis_();

        if (1) {
            releases_();
        }

        // Serialize each machine,
        machines_();

        // file's legend then
        legend_();

        // the footer.
        footer_();
    }


private:

    inline float calculate_tick_step(void) const
    {
        const float desired_tick_count = 12.0f;

        const float rough_step =
            max_time /
            desired_tick_count;

        const float magnitude =
            std::pow(
                10.0f,
                std::floor(
                    std::log10(
                        rough_step)));

        const float normalized =
            rough_step /
            magnitude;

        if (normalized <= 1.0f) {
            return 1.0f * magnitude;
        }

        if (normalized <= 2.0f) {
            return 2.0f * magnitude;
        }

        if (normalized <= 5.0f) {
            return 5.0f * magnitude;
        }

        return 10.0f * magnitude;
    }

    inline float time_to_x(const float time) const { return left_margin + time * time_scale; }


    void header_(void);
    void axis_(void);
    void releases_(void);
    void machines_(void);
    void legend_(void);
    void footer_(void);


    int serialize_single_machine(const MachineID machine_id)
    {
        const MURSER_MachineProperties & the_machine = schedule.machines.at(machine_id);
        int rc = 0;
        (void) rc;  // @TODO



        const struct MURSER_MachineStatistics stats = ScheduleDecoder(instance).stats(schedule, machine_id);


        /*  Layout. */

        const float pos_y = machine_start_y + machine_spacing * (float) machine_id;
        const float bar_y_min = pos_y - machine_height / 2.0f;

        rc = fprintf(stream,
            "\t\t\t<g\n"
            "\t\t\t\tclass=\"machine\"\n"
            "\t\t\t\tdata-machine=\"%u\"\n"
            "\t\t\t\tdata-label=\"M_{ %u }\"\n"
            "\t\t\t\tdata-scheduled-jobs=\"%u\"\n"
            "\t\t\t\tdata-completion-time=\"%u\"\n"
            "\t\t\t\tdata-idle-time=\"%u\"\n"
            "\t\t\t\tdata-active-time=\"%u\"\n"
            "\t\t\t\tdata-resource-consumption=\"%u\"\n"
            "\t\t\t\tdata-completion-x=\"%g\">\n"
            "\n",
            machine_id + 1u,
            machine_id + 1u,
            stats.scheduled_jobs,
            stats.completion_time,
            stats.idle_time,
            stats.active_time,
            stats.resource_consumption,
            time_to_x((float) stats.completion_time));


        // Hitbox.
        fprintf(
            stream,
            "\t\t\t\t<rect\n"
            "\t\t\t\t\tclass=\"machine-hitbox\"\n"
            "\t\t\t\t\tx=\"%0.2f\"\n"
            "\t\t\t\t\ty=\"%0.2f\"\n"
            "\t\t\t\t\twidth=\"%0.2f\"\n"
            "\t\t\t\t\theight=\"%0.2f\"/>\n"
            "\n",
            left_margin,
            pos_y - machine_spacing / 2.0f,
            plot_width,
            machine_spacing);


        fprintf(
            stream,
            "                <line\n"
            "                    class=\"machine-line\"\n"
            "                    x1=\"%0.2f\"\n"
            "                    y1=\"%0.2f\"\n"
            "                    x2=\"%0.2f\"\n"
            "                    y2=\"%0.2f\" />\n"
            "\n",
            left_margin,
            pos_y,
            left_margin + plot_width,
            pos_y);


        // Label.
        fprintf(
            stream,
            "                <g\n"
            "                    class=\"machine-label\"\n"
            "                    data-x=\"%0.3f\"\n"
            "                    data-y=\"%0.3f\"></g>\n"
            "\n",
            left_margin - 15.0f,
            pos_y);


        /*
         * Jobs.
         */

        float last_job_finish_time = 0.0f;
        JobID last_job_id = NULL_JOB;


        for (JobID job_id : the_machine.sequence)
        {
            serialize_job_on_machine(
                the_machine,
                job_id,
                last_job_id,
                last_job_finish_time,
                pos_y,
                bar_y_min);


            /*
             * The job procedure needs to update these.
             *
             * We can alternatively return them as a small struct.
             */

            const float release_time =
                (float)
                instance.release_times.at(job_id);

            const float job_start_time =
                std::max(
                    last_job_finish_time,
                    release_time);

            const float setup_time =
                (float)
                instance.setup(machine_id, last_job_id, job_id);

            const float processing_time =
                (float)
                instance.processing_times
                    .at(job_id)
                    .at(machine_id);

            last_job_finish_time =
                job_start_time +
                setup_time +
                processing_time;

            last_job_id =
                job_id;
        }


        fprintf(
            stream,
            "            </g>\n"
            "\n");

        return 0;
    }


    int serialize_job_on_machine(
        const MURSER_MachineProperties the_machine,
        const JobID job_id,
        const JobID last_job_id,
        const float last_job_finish_time,
        const float pos_y,
        const float bar_y_min)
    {
        int rc = 0;


        /*  Job properties. */

        const float release_time        = (float) instance.release_times.at(job_id);
        const float job_start_time      = std::max( last_job_finish_time, release_time);
        const float setup_time          = (float) instance.setup(the_machine.machine_id, last_job_id, job_id);
        const float processing_time     = (float) instance.processing_times.at(job_id).at(the_machine.machine_id);
        const float processing_start    = job_start_time + setup_time;
        const float job_finish_time     = processing_start + processing_time;

        rc = fprintf(
            stream,
            "\t\t\t\t<g\n"
            "\t\t\t\t\tclass=\"job\"\n"
            "\t\t\t\t\tdata-job=\"%u\"\n"
            "\t\t\t\t\tdata-machine=\"%u\"\n"
            "\t\t\t\t\tdata-label=\"J_{%u}\"\n"
            "\t\t\t\t\tdata-release=\"%g\"\n"
            "\t\t\t\t\tdata-setup=\"%g\"\n"
            "\t\t\t\t\tdata-processing=\"%g\"\n"
            "\t\t\t\t\tdata-start=\"%g\"\n"
            "\t\t\t\t\tdata-end=\"%g\"\n"
            "\t\t\t\t\tdata-antecedent=\"%u\">\n"
            "\n",
            job_id + 1u,
            the_machine.machine_id + 1u,
            job_id + 1u,
            release_time,
            setup_time,
            processing_time,
            job_start_time,
            job_finish_time,
            (last_job_id == NULL_JOB) ? 0u : last_job_id + 1u); // printed 1-based, 0 for none



        /*  Layout variables. */

        const float setup_x             = time_to_x(job_start_time);
        const float setup_width         = setup_time * time_scale;
        const float processing_x        = time_to_x(processing_start);
        const float processing_width    = processing_time * time_scale;


        // STSD.
        if (setup_time > 0.0f) {
            rc = fprintf(
                stream,
                "\t\t\t\t\t<rect\n"
                "                        class=\"setup\"\n"
                "                        x=\"%0.3f\"\n"
                "                        y=\"%0.3f\"\n"
                "                        width=\"%0.3f\"\n"
                "                        height=\"%0.3f\" />\n"
                "\n",
                setup_x,
                bar_y_min,
                setup_width,
                machine_height);
        }


        // Processing times.
        if (processing_time > 0.0f) {
            rc = fprintf(
                stream,
                "                    <rect\n"
                "                        class=\"processing\"\n"
                "                        x=\"%0.3f\"\n"
                "                        y=\"%0.3f\"\n"
                "                        width=\"%0.3f\"\n"
                "                        height=\"%0.3f\" />\n"
                "\n",
                processing_x,
                bar_y_min,
                processing_width,
                machine_height);
        }


        // Job label.
        // (if big enough to fit it...)
        //if (processing_width >= job_label_min_width)
        {
            // centralized label...
            const float label_x = processing_x + processing_width / 2.0f;

            rc = fprintf(
                stream,
                "                    <g\n"
                "                        class=\"job-label\"\n"
                "                        data-x=\"%0.3f\"\n"
                "                        data-y=\"%0.3f\"></g>\n"
                "\n",
                label_x,
                pos_y);
        }


        rc = fprintf(
            stream,
            "                </g>\n"
            "\n");


        if (rc != 0) {
            // @TODO
        }


        return 0;
    }

};


void SVG_Serializer::header_(void)
{
    fprintf(
           stream,
           "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
           "<svg xmlns=\"http://www.w3.org/2000/svg\"\n"
           "     viewBox=\"0 0 %0.2f %0.2f\">\n"
           "\n"
           "    <defs>\n"
           "        <pattern\n"
           "            id=\"setup-pattern\"\n"
           "            patternUnits=\"userSpaceOnUse\"\n"
           "            width=\"8\"\n"
           "            height=\"8\"\n"
           "            patternTransform=\"rotate(45)\">\n"
           "            <line\n"
           "                x1=\"0\"\n"
           "                y1=\"0\"\n"
           "                x2=\"0\"\n"
           "                y2=\"8\"\n"
           "                stroke=\"#707070\"\n"
           "                stroke-width=\"2\"/>\n"
           "                vector-effect=\"non-scaling-stroke\"\n"
           "        </pattern>\n"
           "    </defs>\n"
           "\n"
           "\t<g id=\"gantt\"\n"
           "\t\tdata-solution-id=\"%zu\"\n"
           "\t\tdata-instance=\"%s\"\n"
           "\t\tdata-budget=\"%u\"\n"
           "\t\tdata-makespan=\"%u\"\n"
           "\t\tdata-bottleneck=\"%u\"\n"
           "\t\tdata-resource-consumption=\"%u\"\n"
           "\t\tdata-bottom=\"%g\">\n"
           "\n",
           schedule_width,
           svg_height,
           schedule.solution_id,
           instance.meta.filename.c_str(),
           instance.resc_budget,
           schedule.makespan,
           schedule.bottleneck_machine,
           schedule.resource_consumption,
           machine_start_y + machine_spacing * (float) instance.machine_qtt);
}


void SVG_Serializer::axis_(void)
{
        fprintf(
            stream,
            "\t\t<g id=\"axis\">\n"
            "\n"
            "\t\t\t<line\n"
            "\t\t\tclass=\"time-axis\"\n"
            "\t\t\tx1=\"%0.2f\"\n"
            "\t\t\ty1=\"%0.2f\"\n"
            "\t\t\tx2=\"%0.2f\"\n"
            "\t\t\ty2=\"%0.2f\" />\n",
            left_margin,
            axis_y,
            left_margin + plot_width,
            axis_y);


        for (
            float t = 0.0f,
            T = max_time + 0.5f * tick_step;

            t <= T;

            t += tick_step)
        {
            const float x =
                time_to_x(t);

            if (
                x >
                left_margin +
                plot_width +
                0.01f)
            {
                break;
            }


            fprintf(
                stream,
                "\n"
                "            <line\n"
                "                class=\"time-tick\"\n"
                "                x1=\"%0.2f\"\n"
                "                y1=\"%0.2f\"\n"
                "                x2=\"%0.2f\"\n"
                "                y2=\"%0.2f\" />\n"
                "\n"
                "            <g\n"
                "                class=\"time-label\"\n"
                "                data-value=\"%g\"\n"
                "                data-x=\"%0.3f\"\n"
                "                data-y=\"%0.3f\"></g>\n",
                x,
                axis_y - 5.0f,
                x,
                axis_y + 5.0f,
                t,
                x,
                axis_y - 10.0f);
        }


        fprintf(
            stream,
            "\n"
            "            <g\n"
            "                class=\"axis-title\"\n"
            "                data-label=\"t\"\n"
            "                data-x=\"%0.3f\"\n"
            "                data-y=\"%0.3f\"></g>\n"
            "\n"
            "        </g>\n",
            left_margin + plot_width + 10.0f,
            axis_y + 5.0f);


        fprintf(stream,
            "\t\t<g id=\"selection-overlay\">\n"
            "\t\t</g>\n"
            );
    }


void SVG_Serializer::releases_(void)
{
    fprintf(
        stream,
        "\n"
        "        <g id=\"release-times\">\n"
        "\n");


    for (
        JobID job_id = 0u;
        job_id < instance.job_qtt;
        ++job_id)
    {
        const uint32_t release_time =
            instance.release_times.at(job_id);

        const float x =
            time_to_x(
                (float) release_time);

        const float y =
            release_base_y;


        fprintf(
            stream,
            "            <g\n"
            "                class=\"release-time\"\n"
            "                data-job=\"%u\"\n"
            "                data-release=\"%u\"\n"
            "                data-label=\"r_{%u}\"\n"
            "                data-x=\"%0.3f\"\n"
            "                data-y=\"%0.3f\"></g>\n",
            job_id + 1u,
            release_time,
            job_id + 1u,
            x,
            y);
    }


    fprintf(
        stream,
        "\n"
        "        </g>\n");
}


void SVG_Serializer::machines_(void)
{
    fprintf(
        stream,
        "\n"
        "        <g id=\"machines\">\n"
        "\n");


    for (MachineID machine_id = 0u; machine_id < instance.machine_qtt; ++ machine_id)
    {
        serialize_single_machine(machine_id);
    }


    fprintf(
        stream,
        "        </g>\n");
}


void SVG_Serializer::legend_(void)
{
    fprintf(
        stream,
        "\n"
        "        <g id=\"legend\">\n"
        "\n"
        "            <rect\n"
        "                class=\"setup\"\n"
        "                x=\"%0.2f\"\n"
        "                y=\"%0.2f\"\n"
        "                width=\"28\"\n"
        "                height=\"16\" />\n"
        "\n"
        "            <text\n"
        "                class=\"legend-label\"\n"
        "                x=\"%0.2f\"\n"
        "                y=\"%0.2f\">Setup</text>\n"
        "\n"
        "            <rect\n"
        "                class=\"processing\"\n"
        "                x=\"%0.2f\"\n"
        "                y=\"%0.2f\"\n"
        "                width=\"28\"\n"
        "                height=\"16\" />\n"
        "\n"
        "            <text\n"
        "                class=\"legend-label\"\n"
        "                x=\"%0.2f\"\n"
        "                y=\"%0.2f\">Processing</text>\n"
        "\n"
        "            <line\n"
        "                class=\"idle\"\n"
        "                x1=\"%0.2f\"\n"
        "                y1=\"%0.2f\"\n"
        "                x2=\"%0.2f\"\n"
        "                y2=\"%0.2f\" />\n"
        "\n"
        "            <text\n"
        "                class=\"legend-label\"\n"
        "                x=\"%0.2f\"\n"
        "                y=\"%0.2f\">Idle</text>\n"
        "\n"
        "        </g>\n",
        left_margin,
        legend_y,
        left_margin + 38.0f,
        legend_y + 13.0f,

        left_margin + 220.0f,
        legend_y,
        left_margin + 258.0f,
        legend_y + 13.0f,

        left_margin + 470.0f,
        legend_y + 8.0f,
        left_margin + 500.0f,
        legend_y + 8.0f,
        left_margin + 510.0f,
        legend_y + 13.0f);
}


void SVG_Serializer::footer_(void)
{
    fprintf(stream,
        "\n"
        "    </g>\n"
        "\n"
        "</svg>\n");
}

#include <map>

int Schedule::write_gantt_svg(const MURSER_Instance & instance_, const char * filename) const
{   (void) instance_;
    FILE * const svg_file = fopen(filename, "w");

    if (svg_file == NULL) {
        hlog_error("Couldn't open the file " HLOG_FMT_STRING ".", filename);
        return -1;
    }


    if (1) {
        SVG_Serializer serializer(svg_file, * this, instance_);
        serializer.serialize();
        fclose(svg_file);
        return 0;
    }


    /*
     *
     * Layout
     *
     */

    const float plot_width = 1400.0f;

    const float left_margin  = 100.0f;
    const float right_margin = 30.0f;

    const float axis_y = 100.0f;

    const float machine_start_y = 180.0f;
    const float machine_spacing = 80.0f;
    const float machine_height  = 48.0f;

    const float release_base_y = 70.0f;
    const float release_step_y = 15.0f;

    const float legend_gap = 45.0f;

    const float max_time = std::max(1.0f, (float) evalSol);


    /*
     *  Scheduling time -> SVG coordinates.
     */

    const float time_scale = plot_width / max_time;

    const float schedule_width = left_margin + plot_width + right_margin;

    const float legend_y = machine_start_y + machine_spacing * (float) instance_.machine_qtt + legend_gap;

    const float svg_height = legend_y + 45.0f;


    /*
     * Time ticks
     */

    const float desired_tick_count = 12.0f;

    const float rough_step =
        max_time / desired_tick_count;

    const float magnitude =
        std::pow(
            10.0f,
            std::floor(
                std::log10(rough_step)));

    const float normalized =
        rough_step / magnitude;

    float tick_step;

    if (normalized <= 1.0f) {
        tick_step = 1.0f * magnitude;
    }
    else if (normalized <= 2.0f) {
        tick_step = 2.0f * magnitude;
    }
    else if (normalized <= 5.0f) {
        tick_step = 5.0f * magnitude;
    }
    else {
        tick_step = 10.0f * magnitude;
    }


    /*
     *
     * SVG
     *
     */

    // Header.
    fprintf(
        svg_file,
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<svg xmlns=\"http://www.w3.org/2000/svg\"\n"
        "     viewBox=\"0 0 %0.2f %0.2f\">\n"
        "\n"
        "    <defs>\n"
        "        <pattern\n"
        "            id=\"setup-pattern\"\n"
        "            patternUnits=\"userSpaceOnUse\"\n"
        "            width=\"8\"\n"
        "            height=\"8\"\n"
        "            patternTransform=\"rotate(45)\">\n"
        "            <line\n"
        "                x1=\"0\"\n"
        "                y1=\"0\"\n"
        "                x2=\"0\"\n"
        "                y2=\"8\"\n"
        "                stroke=\"#707070\"\n"
        "                stroke-width=\"2\" />\n"
        "        </pattern>\n"
        "    </defs>\n"
        "\n"
        "    <g id=\"gantt\">\n"
        "\n",
        schedule_width,
        svg_height);


    /*
     * Time axis
     */

    fprintf(
        svg_file,
        "        <g id=\"axis\">\n"
        "\n"
        "            <line\n"
        "                class=\"time-axis\"\n"
        "                x1=\"%0.2f\"\n"
        "                y1=\"%0.2f\"\n"
        "                x2=\"%0.2f\"\n"
        "                y2=\"%0.2f\" />\n",
        left_margin,
        axis_y,
        left_margin + plot_width,
        axis_y);


    for (float t = 0.0f, T = max_time + 0.5f * tick_step; t <= T; t += tick_step) {
        const float x =
            left_margin +
            t * time_scale;

        if (
            x >
            left_margin +
            plot_width +
            0.01f)
        {
            break;
        }

        fprintf(
            svg_file,
            "\n"
            "            <line\n"
            "                class=\"time-tick\"\n"
            "                x1=\"%0.2f\"\n"
            "                y1=\"%0.2f\"\n"
            "                x2=\"%0.2f\"\n"
            "                y2=\"%0.2f\" />\n"
            "\n"
            "            <g\n"
            "                class=\"time-label\"\n"
            "                data-value=\"%g\"\n"
            "                data-x=\"%0.3f\"\n"
            "                data-y=\"%0.3f\"></g>\n",
            x,
            axis_y - 5.0f,
            x,
            axis_y + 5.0f,
            t,
            x,
            axis_y - 10.0f);
    }


    // Axis title.
    // Kept as metadata as well so JS/KaTeX can render it.

    fprintf(
        svg_file,
        "\n"
        "            <g\n"
        "                class=\"axis-title\"\n"
        "                data-label=\"t\"\n"
        "                data-x=\"%0.3f\"\n"
        "                data-y=\"%0.3f\"></g>\n"
        "\n"
        "        </g>\n",
        left_margin + plot_width + 10.0f,
        axis_y + 5.0f);


    if (0)
    {   // Release times.

        std::map<uint32_t, uint32_t> release_levels;

        fprintf(
            svg_file,
            "\n"
            "        <g id=\"release-times\">\n"
            "\n");


        for (JobID job_id = 0u; job_id < instance_.job_qtt; ++ job_id)
        {
            const uint32_t release_time =
                instance_.release_times.at(job_id);

            const uint32_t level =
                release_levels[release_time]++;

            const float x =
                left_margin +
                (float) release_time *
                    time_scale;

            const float y =
                release_base_y -
                release_step_y *
                    (float) level;


            /*
             *  No visible text here.
             *  gantt-viz.js will use data-label with KaTeX.
             */

            fprintf(
                svg_file,
                "            <g\n"
                "                class=\"release-time\"\n"
                "                data-job=\"%u\"\n"
                "                data-release=\"%u\"\n"
                "                data-label=\"r_{%u}\"\n"
                "                data-x=\"%0.3f\"\n"
                "                data-y=\"%0.3f\"></g>\n",
                job_id + 1u,
                release_time,
                job_id + 1u,
                x,
                y);
        }


        fprintf(
            svg_file,
            "\n"
            "        </g>\n");
    }



    {   // Machines.
        //


        fprintf(
               svg_file,
               "\n"
               "        <g id=\"machines\">\n"
               "\n");
    }


    for (MachineID machine_id = 0u; machine_id < instance_.machine_qtt; ++ machine_id) {
        const float pos_y =
            machine_start_y +
            machine_spacing *
                (float) machine_id;

        const float bar_y_min =
            pos_y -
            machine_height / 2.0f;


        /*
         * Machine group.
         */

        fprintf(
            svg_file,
            "            <g\n"
            "                class=\"machine\"\n"
            "                data-machine=\"%u\"\n"
            "                data-label=\"M_{%u}\">\n"
            "\n",
            machine_id + 1u,
            machine_id + 1u);


        /*
         * Machine baseline.
         */

        fprintf(
            svg_file,
            "                <line\n"
            "                    class=\"machine-line\"\n"
            "                    x1=\"%0.2f\"\n"
            "                    y1=\"%0.2f\"\n"
            "                    x2=\"%0.2f\"\n"
            "                    y2=\"%0.2f\" />\n"
            "\n",
            left_margin,
            pos_y,
            left_margin + plot_width,
            pos_y);


        // Machine label position.
        fprintf(
            svg_file,
            "                <g\n"
            "                    class=\"machine-label\"\n"
            "                    data-x=\"%0.3f\"\n"
            "                    data-y=\"%0.3f\"></g>\n"
            "\n",
            left_margin - 15.0f,
            pos_y);


        /*
         * Jobs
         */

        float last_job_finish_time = 0.0f;
        JobID last_job_id = NULL_JOB;


        for (JobID job_id : machines[machine_id].sequence)
        {
            // Job's properties.
            const float release_time = (float) instance_.release_times.at(job_id);
            const float job_start_time = std::max(last_job_finish_time,release_time);
            const float setup_time = (float) instance_.setup(machine_id, last_job_id, job_id);
            const float processing_time = (float) instance_.processing_times.at(job_id).at(machine_id);
            const float processing_start = job_start_time + setup_time;
            const float job_finish_time = processing_start + processing_time;


            // Convert scheduling time to SVG coordinates.
            const float setup_x = left_margin + job_start_time * time_scale;
            const float setup_width = setup_time * time_scale;
            const float processing_x = left_margin + processing_start * time_scale;
            const float processing_width = processing_time * time_scale;


            /*
             * Job group
             */

            fprintf(
                svg_file,
                "                <g\n"
                "                    class=\"job\"\n"
                "                    data-job=\"%u\"\n"
                "                    data-machine=\"%u\"\n"
                "                    data-label=\"J_{%u}\"\n"
                "                    data-release=\"%g\"\n"
                "                    data-setup=\"%g\"\n"
                "                    data-processing=\"%g\"\n"
                "                    data-start=\"%g\"\n"
                "                    data-end=\"%g\">\n"
                "\n",
                job_id + 1u,
                machine_id + 1u,
                job_id + 1u,
                release_time,
                setup_time,
                processing_time,
                job_start_time,
                job_finish_time);


            if (setup_time > 0.0f) {
                fprintf(
                    svg_file,
                    "                    <rect\n"
                    "                        class=\"setup\"\n"
                    "                        x=\"%0.3f\"\n"
                    "                        y=\"%0.3f\"\n"
                    "                        width=\"%0.3f\"\n"
                    "                        height=\"%0.3f\" />\n"
                    "\n",
                    setup_x,
                    bar_y_min,
                    setup_width,
                    machine_height);
            }


            if (processing_time > 0.0f) {
                fprintf(
                    svg_file,
                    "                    <rect\n"
                    "                        class=\"processing\"\n"
                    "                        x=\"%0.3f\"\n"
                    "                        y=\"%0.3f\"\n"
                    "                        width=\"%0.3f\"\n"
                    "                        height=\"%0.3f\" />\n"
                    "\n",
                    processing_x,
                    bar_y_min,
                    processing_width,
                    machine_height);
            }



            /*
             * Label position.
             *
             * The text itself is NOT emitted into the SVG.
             */

            //if (processing_width >= 28.0f)
            {

                const float label_x =
                    processing_x +
                    processing_width / 2.0f;

                const float label_y =
                    pos_y;


                fprintf(
                    svg_file,
                    "                    <g\n"
                    "                        class=\"job-label\"\n"
                    "                        data-x=\"%0.3f\"\n"
                    "                        data-y=\"%0.3f\"></g>\n"
                    "\n",
                    label_x,
                    label_y);
            }


            fprintf(
                svg_file,
                "                </g>\n"
                "\n");


            last_job_finish_time =
                job_finish_time;

            last_job_id =
                job_id;
        }


        fprintf(
            svg_file,
            "            </g>\n"
            "\n");
    }


    fprintf(
        svg_file,
        "        </g>\n");


    /*
     * ============================================================
     * Legend
     * ============================================================
     *
     * The legend remains ordinary SVG geometry/text for now.
     * It does not need mathematical rendering.
     */

    fprintf(
        svg_file,
        "\n"
        "        <g id=\"legend\">\n"
        "\n"
        "            <rect\n"
        "                class=\"setup\"\n"
        "                x=\"%0.2f\"\n"
        "                y=\"%0.2f\"\n"
        "                width=\"28\"\n"
        "                height=\"16\" />\n"
        "\n"
        "            <text\n"
        "                class=\"legend-label\"\n"
        "                x=\"%0.2f\"\n"
        "                y=\"%0.2f\">Preparo</text>\n"
        "\n"
        "            <rect\n"
        "                class=\"processing\"\n"
        "                x=\"%0.2f\"\n"
        "                y=\"%0.2f\"\n"
        "                width=\"28\"\n"
        "                height=\"16\" />\n"
        "\n"
        "            <text\n"
        "                class=\"legend-label\"\n"
        "                x=\"%0.2f\"\n"
        "                y=\"%0.2f\">Processamento</text>\n"
        "\n"
        "            <line\n"
        "                class=\"idle\"\n"
        "                x1=\"%0.2f\"\n"
        "                y1=\"%0.2f\"\n"
        "                x2=\"%0.2f\"\n"
        "                y2=\"%0.2f\" />\n"
        "\n"
        "            <text\n"
        "                class=\"legend-label\"\n"
        "                x=\"%0.2f\"\n"
        "                y=\"%0.2f\">Ociosidade</text>\n"
        "\n"
        "        </g>\n"
        "\n"
        "    </g>\n"
        "\n"
        "</svg>\n",
        left_margin,
        legend_y,
        left_margin + 38.0f,
        legend_y + 13.0f,

        left_margin + 220.0f,
        legend_y,
        left_margin + 258.0f,
        legend_y + 13.0f,

        left_margin + 470.0f,
        legend_y + 8.0f,
        left_margin + 500.0f,
        legend_y + 8.0f,
        left_margin + 510.0f,
        legend_y + 13.0f);


    fclose(svg_file);

    return 0;
}
