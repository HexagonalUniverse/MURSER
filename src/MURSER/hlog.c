/** @file       <MURSER/hlog.c>
 *  @brief		Logging system.
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/

// DEIXANDO A DEPENDÊNCIA DO SDL DE LADO POR ENQUANTO POR PORTABILIDADE...
#define HLOG_MULTITHREAD                1
#define HLOG_THREAD_SDL                 0
#define HLOG_THREAD_PTHREAD             1

#define ANSI_ESCAPE_CODE_FILE_STREAM    stderr
#define HLOG_MAX_MSG_SIZE               4096u


#define HLOG_VERSION_MAJOR  0
#define HLOG_VERSION_MINOR  0
#define HLOG_VERSION_PATCH  0


#include <time.h>
#include <string.h>
#include <stdlib.h>

#include <hlog.h>




/*
 * 
 *  Style
 *
 */

#define s_fg_blue(b, c)          aec_fg_s(b, c, 75, 135, 225)
#define s_fg_blue2(b, c)          aec_fg_s(b, c, 75, 135, 225)
#define s_fg_red(b, c)           aec_fg_s(b, c, 175, 75, 75)
#define s_fg_red2(b, c)          aec_fg_s(b, c, 251, 77, 61)
#define s_fg_yellow(b, c)        aec_fg_s(b, c, 237, 225, 96)
#define s_fg_green(b, c)	    aec_fg_s(b, c, 75, 225, 75)
#define s_fg_gray(b, c)	        aec_fg_s(b, c, 75, 75, 75)

#define fg_blue()          aec_fg_l(75, 135, 225, stderr)
#define fg_red()           aec_fg_l(175, 75, 75, stderr)
#define fg_red2()          aec_fg_l(251, 77, 61, stderr)
#define fg_yellow()        aec_fg_l(237, 225, 96, stderr)
#define fg_green()	        aec_fg_l(75, 225, 75, stderr)
#define fg_gray()	        aec_fg_l(75, 75, 75, stderr)


/*
    4392F1
    172A3A
    004346
    09BC8A
    DC493A
    FFFC99
    D57A66
    694D75
    1B5299
    D57A66

    #558B6E
*/
// 

/*
 *
 *  Time
 *
 */


static int get_localtime(time_t * const current_time)
{
    struct tm local_time = { 0 };
    
#if defined(_WIN32)
    const errno_t error = localtime_s(&local_time, current_time);
    if (error != 0) {
        return - 1;
    }

#elif defined(__linux__)
    const void * const rc_ = localtime_r(current_time, &local_time);
    if (rc_ != NULL) {
        // Deu errado.
        return - 1;
    }

#else
#error "Unhandled OS"
#endif


    return 0;
}





/*
 * 
 *  Logging state
 *
 */

/**
 *  The logging message.
 */
typedef struct hlog_log {
    size_t          msg_size;
    char            msg[HLOG_MAX_MSG_SIZE];
    _HLogMsgContext ctx;
} HLogMsg;



/*
 *  Threading
 */

#if HLOG_MULTITHREAD
#pragma message("HLOG THREAD")


#if HLOG_THREAD_SDL
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wredundant-decls"
#include <SDL3/SDL.h>
#pragma GCC diagnostic pop


typedef SDL_Mutex *         Mutex;
typedef SDL_Condition *     Condition;
typedef SDL_Thread *        Thread;
typedef int                 ThreadRType;

constexpr ThreadRType DEU_MERDA = - 1;


static inline void lock(Mutex * const mutex)
{
    SDL_LockMutex(* mutex);
}

static inline void unlock(Mutex * const mutex)
{
    SDL_UnlockMutex(* mutex);
}

static inline void cond_signal(Condition * const condition)
{
    SDL_SignalCondition(* condition);
}

static inline void wait_condition(Condition * const condition, Mutex * const mutex)
{
    SDL_WaitCondition(* condition, * mutex);
}

static inline void join(Thread * const thread, int * const thread_status)
{
    SDL_WaitThread(* thread, thread_status);
}



#elif HLOG_THREAD_PTHREAD
#include <pthread.h>

typedef pthread_mutex_t     Mutex;
typedef pthread_cond_t      Condition;
typedef pthread_t           Thread;
typedef void *              ThreadRType;

constexpr ThreadRType DEU_MERDA = NULL;




static inline void lock(Mutex * const mutex)
{
    pthread_mutex_lock(mutex);
}

static inline void unlock(Mutex * const mutex)
{
    pthread_mutex_unlock(mutex);
}

static inline void cond_signal(Condition * const condition)
{
    pthread_cond_signal(condition);
}

static inline void wait_condition(Condition * const condition, Mutex * const mutex)
{
    pthread_cond_wait(condition, mutex);
}

static inline void join(Thread * const thread, int * const thread_status)
{
    void * thread_return = NULL;
    pthread_join(* thread, &thread_return);

    // @TODO fds return
    (void) thread_return;
    (void) thread_status;
}


#endif


#define THREAD_NAME_MAX         4096u
static _Thread_local char __thread_name[THREAD_NAME_MAX] = { 0 };



#define QUEUE_SIZE          512u


typedef struct {
    /*
     *  Parameters
     */

    FILE *              stream;
    Thread              this_thread;


    uint32_t            stream_levels;


    /*
     *  Feedback
     */
    
    int alive;


    /*
     *  Internals
     */
    Mutex           mutex;
    Mutex           outro_mutex;
    Condition       condition;

    size_t  queue_head;
    size_t  queue_size;
    HLogMsg queue[QUEUE_SIZE];
} _IO_ThreadState;



typedef enum {
    HLOG_DISABLED   = 0,
    HLOG_RUNNING    = 1,
    HLOG_SHUTDOWN   = 2,
} HLOG_STATUS;



static struct _hlog_state {
    const char *    application_name;

    HLOG_STATUS     status;

    // Context
    time_t          init_time;



    size_t              stream_count;
    _IO_ThreadState *   io_thread_states;
} STATE = { 0 };


static inline void 
_log_queue_insert(_IO_ThreadState * const state, const HLogMsg * msg)
{
    if (! (msg->ctx.level & state->stream_levels)) {
        return;
    }


    lock(&state->mutex);

    if (state->queue_size >= QUEUE_SIZE) {
        printf("\n\ndeu ruim pra krl\n\n");
        goto UNLOCK;
    }

    //printf("%zu\n", state->queue_size);
    state->queue[(state->queue_head + state->queue_size) % QUEUE_SIZE] = * msg;
    ++ state->queue_size;

    cond_signal(&state->condition);

    UNLOCK:
    unlock(&state->mutex);
}


static inline HLogMsg
_log_queue_pop(_IO_ThreadState * const state)
{
    if (state->queue_size == 0u) {
        return (HLogMsg) { 0 };
    }

    HLogMsg log = state->queue[state->queue_head];
    state->queue[state->queue_head] = (HLogMsg) { 0 };
    
    -- state->queue_size;


    if (state->queue_size == 0u) {
        state->queue_head = 0u;

    }
    else {
        state->queue_head = (state->queue_head + 1) % QUEUE_SIZE;

    }

    return log;
}
#endif // HLOG_MULTITHREAD



/*
 * 
 *  Logging
 *
 */

/**
 *  Integrates serialization.
 *  int rc; size_t size, total_size, buffer_count;
 */
#define INTEGRATE()                                     \
                    if (rc < 0) { return rc; }          \
                    size = (size_t) rc;                 \
                    total_size += size;                 \
                                                        \
                    if (buffer_count > size) {          \
                        buffer_count -= size;           \
                                                        \
                    } else {                            \
                        size            = buffer_count; \
                        buffer_count    = 0u;           \
                                                        \
                    }                                   \
                                                        \
                    if (buffer != NULL) {               \
                        buffer = buffer + size; \
                    }   


static inline int _serialize_level_fg(char * buffer, size_t buffer_count, HLogLevel _Level)
{
    switch (_Level)
    {
    case HLOG_LEVEL_INFO:       return s_fg_gray(buffer, buffer_count);
    case HLOG_LEVEL_WARNING:    return s_fg_yellow(buffer, buffer_count);
    case HLOG_LEVEL_ERROR:      return s_fg_red(buffer, buffer_count);
    case HLOG_LEVEL_FATAL:      return s_fg_red2(buffer, buffer_count);
    case HLOG_LEVEL_DEBUG:      return s_fg_blue(buffer, buffer_count);
    case HLOG_LEVEL_TRACE:      return s_fg_blue2(buffer, buffer_count);
    }

    return - 1;
}


static inline int _serialize_context(char * buffer, size_t buffer_count, bool escape, _HLogMsgContext _MessageContext)
{
    // tracks the return code of `sprintf` family of functions.
    int rc = 0;
    size_t size = 0u;
    size_t total_size = 0u;
    
    /*
     *  Timestamp
     */

    if (escape) {
        rc = s_fg_gray(buffer, buffer_count);
        INTEGRATE();


        if (_MessageContext.level == HLOG_LEVEL_FATAL) {
            rc = aec_bg_s(buffer, buffer_count, 251, 77, 61);
            INTEGRATE();
        }

    }


    struct tm local_time = { 0 };
    const int time_rc = get_localtime(&_MessageContext.time);
    if (time_rc != 0) {
        // @TODO
        // Deu errado.

    }


    strftime(
        buffer,
        buffer_count,
        "%H:%M:%S ",// %Y-%m-%d 
        &local_time
    );
    rc = 9;
    INTEGRATE();


    /*
     *  Thread
     */

    //const SDL_ThreadID thread_id = SDL_GetCurrentThreadID();
    //rc = snprintf(buffer, buffer_count, "[T:%05zu] ", (size_t) thread_id);
    const char * thread_name = hlog_get_thread_name();
    rc = snprintf(buffer, buffer_count, "%-16.16s ", (thread_name == NULL) ? "            " : thread_name);
    INTEGRATE();

    /*
     *  Level
     */

    const char * lvl = "[???]";

    switch (_MessageContext.level)
    {
    case HLOG_LEVEL_INFO:       lvl = "[INF]"; break;
    case HLOG_LEVEL_WARNING:    lvl = "[WRN]"; break;
    case HLOG_LEVEL_ERROR:      lvl = "[ERR]"; break;
    case HLOG_LEVEL_FATAL:      lvl = "[FTL]"; break;
    case HLOG_LEVEL_DEBUG:      lvl = "[DBG]"; break;
    case HLOG_LEVEL_TRACE:      lvl = "[TRC]"; break;
    }


    if (escape) {
        rc = _serialize_level_fg(buffer, buffer_count, _MessageContext.level); 
        INTEGRATE();
    }

    rc = snprintf(buffer, buffer_count, "%s ", lvl); 
    INTEGRATE();
    
    if (escape) {
        rc = aec_reset_s(buffer, buffer_count); 
        INTEGRATE();
    }


    /*
     *  Module
     */

    if (escape) {
        rc = aec_fg_s(buffer, buffer_count, _MessageContext.module_color.r, _MessageContext.module_color.g, _MessageContext.module_color.b);
        INTEGRATE();
    }

    rc = snprintf(buffer, buffer_count, "%-16s ", _MessageContext.module_name);
    INTEGRATE();

    if (escape) {
        rc = aec_reset_s(buffer, buffer_count); 
        INTEGRATE();
    }
    

    /*
     *  Function name
     */

    if (_MessageContext.level == HLOG_LEVEL_TRACE) {
        if (escape) {
            rc = _serialize_level_fg(buffer, buffer_count, _MessageContext.level);
            INTEGRATE();
        }

        rc = snprintf(buffer, buffer_count, "[%20s:%04u] ", _MessageContext.function_name, _MessageContext.line); 
        INTEGRATE();

        if (escape) {
            rc = aec_reset_s(buffer, buffer_count);
            INTEGRATE();
        }
    }

    return (int) total_size;
}


static int _serialize_log_msg(char * buffer, size_t buffer_count, _HLogMsgContext _MessageContext, const char * _FormatMsg, va_list arguments) {

    int rc = 0;
    size_t size = 0u;
    size_t total_size = 0u;


    // context.
    rc = _serialize_context(buffer, buffer_count, true, _MessageContext);
    INTEGRATE();

    // msg itself.
    rc = vsnprintf(buffer, buffer_count, _FormatMsg, arguments);
    INTEGRATE();

    rc = snprintf(buffer, buffer_count, "\n");
    INTEGRATE();

    return (int) total_size;
}


static inline void _hlog_write(FILE * const _Stream, const HLogMsg * log, Mutex * const outro_mutex)
{
    lock(outro_mutex);

    fprintf(_Stream, "%s", log->msg);
    fflush(_Stream);

    unlock(outro_mutex);
}


/**
 *  Streams the logging message across the output files.
 */
static inline void 
_hlog_stream(HLogMsg * const log)
{
    // Attempting to push into all IO threads...
    // The loop may not block for that much, as stream_count is supposedly not that big.
    for (size_t stream_index = 0u; stream_index < STATE.stream_count; ++ stream_index) {

        _log_queue_insert(STATE.io_thread_states + stream_index, log);
    }
}


HLOG_API void 
__hlog(_HLogMsgContext _MessageContext, const char * _FormatMsg, ...)
{
    if (STATE.status != HLOG_RUNNING) {
        // @TODO if it is not running, what to do with the logging message?
        return;
    }


    const time_t now = time(NULL);
    _MessageContext.time = (int64_t) now;
    

    va_list arguments;
    va_start(arguments, _FormatMsg);

    /*
     *  Building the log message.
     */

    HLogMsg log = {
        .msg_size   = 0u,
        .msg        = { 0 },
        .ctx        = _MessageContext,
    };

    int rc = _serialize_log_msg(log.msg, HLOG_MAX_MSG_SIZE - 1u, _MessageContext, _FormatMsg, arguments);

    va_end(arguments);

    if (rc < 0) {
        // @TODO Handle error!
        fprintf(stderr, "\n\n=== HLOG ERROR ===\n\n\n");
        return;
    }

    log.msg_size = (size_t) rc;



    /*
     *  Streaming it.
     */

    _hlog_stream(&log);
}





/*
 * 
 *	IO thread
 * 
 */

static void _print_stream_header(_IO_ThreadState * const state)
{
    struct tm local_time = { 0 };
    const int time_rc = get_localtime(&STATE.init_time);
    if (time_rc != 0) {
        // @TODO
    }

    char time_buffer[64] = { 0 };
    strftime(
        time_buffer,
        sizeof(time_buffer) - 1u,
        "%Y-%m-%d %H:%M:%S ",
        &local_time
    );

    fprintf(state->stream, "%s running ", STATE.application_name);
    fprintf(state->stream, "HLOG v" HLOG_FMT_UINT "." HLOG_FMT_UINT "." HLOG_FMT_UINT ", ",
        HLOG_VERSION_MAJOR, HLOG_VERSION_MINOR, HLOG_VERSION_PATCH);
    fprintf(state->stream, "initialized at %s\n", time_buffer);
    fflush(state->stream);



    fprintf(state->stream, "Logging header:\n");
    fprintf(state->stream, "%-8s %-16s [%3s] %-16s %s\n",
        "TIME",
        "THREAD",
        "LVL",
        "MODULE",
        "MESSAGE"
    );
    fprintf(state->stream, "%-8s %-16s %5s %-16s %s\n",
        "====",
        "=====",
        "=====",
        "======",
        "======="
    );

    fflush(state->stream);

}


static ThreadRType
__thread_io(void * const data)
{
    _IO_ThreadState * const state = (_IO_ThreadState *) data;
    if (state == NULL) {
        return DEU_MERDA;

    } else if (state->stream == NULL) {
        hlog_error("Invalid stream");
        return DEU_MERDA;
    }


    {
#if HLOG_THREAD_SDL

        state->mutex = SDL_CreateMutex();
        if (state->mutex == NULL) {
            return DEU_MERDA;
        }

        state->outro_mutex = SDL_CreateMutex();
        if (state->outro_mutex == NULL) {
            SDL_DestroyMutex(state->mutex);
            return DEU_MERDA;
        }

        state->condition = SDL_CreateCondition();
        if (state->condition == NULL) {
            SDL_DestroyMutex(state->mutex);
            SDL_DestroyMutex(state->outro_mutex);
            return DEU_MERDA;
        }

#elif HLOG_THREAD_PTHREAD
        int rc = 0;
        rc = pthread_mutex_init(&state->mutex, NULL);
        rc = pthread_mutex_init(&state->outro_mutex, NULL);
        rc = pthread_cond_init(&state->condition, NULL);

        // @TODO sequential check...
        (void) rc;
#endif

    }


    state->alive = 1;


    _print_stream_header(state);


    for (;;) {
        lock(&state->mutex);

        // awaiting use.
        while ((state->queue_size == 0u) && (STATE.status == HLOG_RUNNING)) {
            wait_condition(&state->condition, &state->mutex);

        }

        // awake. was that to be shut down?
        if ((state->queue_size == 0u) && (STATE.status != HLOG_RUNNING)) {
            unlock(&state->mutex);
            break;
        }


        /*
         *  Consuming
         */

        HLogMsg log = _log_queue_pop(state);
        unlock(&state->mutex);

        _hlog_write(state->stream, &log, &state->outro_mutex);
    }


    {
#if HLOG_THREAD_SDL

        SDL_DestroyMutex(state->mutex);
        SDL_DestroyMutex(state->outro_mutex);
        SDL_DestroyCondition(state->condition);

#elif HLOG_THREAD_PTHREAD
        pthread_mutex_destroy(&state->mutex);
        pthread_mutex_destroy(&state->outro_mutex);
        pthread_cond_destroy(&state->condition);
#endif


        if ((state->stream != stdout) && (state->stream != stderr)) {
            fclose(state->stream);
        }
    }


    return (ThreadRType) 0;
}





/*
 * 
 *	System lifecycle
 * 
 */

HLOG_API int 
hlog_init(const char * application_name)
{
    STATE.status = HLOG_RUNNING;
    STATE.application_name = application_name;
    STATE.init_time = time(NULL);

#if HLOG_MULTITHREAD
    hlog_set_thread_name_w(L"Main");
    // Apparently one does not need to initialize SDL before using the threading primitives.

    {   /*
         *  Opening the logging streams
         */

        // @TODO MANUALLY TOGGLED THE EXTERNAL REGISTERING OFF.
        STATE.stream_count = 1u;

        STATE.io_thread_states = (_IO_ThreadState *) calloc(STATE.stream_count, sizeof(_IO_ThreadState));
        if (STATE.io_thread_states == NULL) {
            fprintf(stderr, "HLog error: couldn't initialize IO threads\n");
            return - 2;
        }

        // First thread handles stderr.
        STATE.io_thread_states[0].stream = stderr;
        STATE.io_thread_states[0].stream_levels = HLOG_LEVEL_TRACE | HLOG_LEVEL_DEBUG | HLOG_LEVEL_INFO | HLOG_LEVEL_WARNING | HLOG_LEVEL_ERROR | HLOG_LEVEL_FATAL;


        if (0) {
            char filepath[256] = { 0 };
            snprintf(filepath, 256, "%s.log", application_name);

            // Second thread handles another logging file.
            STATE.io_thread_states[1].stream = fopen(filepath, "w");
            STATE.io_thread_states[1].stream_levels = HLOG_LEVEL_INFO | HLOG_LEVEL_WARNING | HLOG_LEVEL_ERROR | HLOG_LEVEL_FATAL | HLOG_LEVEL_DEBUG | HLOG_LEVEL_TRACE;
        }


        for (size_t stream_index = 0u; stream_index < STATE.stream_count; ++ stream_index) {
#if HLOG_THREAD_SDL
            STATE.io_thread_states[stream_index].this_thread = SDL_CreateThread(__thread_io, "HLOG.IO", STATE.io_thread_states + stream_index);
#elif HLOG_THREAD_PTHREAD
            int result = pthread_create(&STATE.io_thread_states[stream_index].this_thread, NULL, __thread_io, STATE.io_thread_states + stream_index);

            if (result != 0) {
                // error
            }
#endif

        }


    }

#endif // HLOG_MULTITHREAD

    return 0;
}


HLOG_API void 
hlog_exit(void)
{
    STATE.status = HLOG_SHUTDOWN;


#if HLOG_MULTITHREAD
    if (STATE.io_thread_states != NULL) {
        for (size_t stream_index = 0u; stream_index < STATE.stream_count; ++ stream_index) {
            if (STATE.io_thread_states[stream_index].alive) {
                lock(&STATE.io_thread_states[stream_index].mutex);
                cond_signal(&STATE.io_thread_states[stream_index].condition);
                unlock(&STATE.io_thread_states[stream_index].mutex);
            }
        }

        for (size_t stream_index = 0u; stream_index < STATE.stream_count; ++ stream_index) {
            if (STATE.io_thread_states[stream_index].alive) {
                int thread_status = 0;
                join(&STATE.io_thread_states[stream_index].this_thread, &thread_status);

                //SDL_DetachThread(THREAD_IO);

                if (thread_status != 0) {
#if HLOG_THREAD_SDL
                    const char * error_msg = SDL_GetError();
#elif HLOG_THREAD_PTHREAD
                    const char * error_msg = "???";
#endif


                    fprintf(stderr, "THREAD STATUS: " HLOG_FMT_INT ", ERROR: " HLOG_FMT_STRING "\n", thread_status, error_msg);
                }
            }
        }

        free(STATE.io_thread_states);
        STATE.io_thread_states = NULL;
    }

#if HLOG_THREAD_SDL
    SDL_Quit();
#endif
#endif // HLOG_MULTITHREAD

}





/*
 * 
 *  String
 *  
 */

HLOG_API const char *
__hlog_string_dir(enum HLOG_DIRECTION _Direction)
{
    switch (_Direction) {
    case HLOG_DIRECTION_SOUTH:       return "S";
    case HLOG_DIRECTION_SOUTH_EAST:  return "SE";
    case HLOG_DIRECTION_EAST:        return "E";
    case HLOG_DIRECTION_NORTH_EAST:  return "NE";
    case HLOG_DIRECTION_NORTH:       return "N";
    case HLOG_DIRECTION_NORTH_WEST:  return "NW";
    case HLOG_DIRECTION_WEST:        return "W";
    case HLOG_DIRECTION_SOUTH_WEST:  return "SW";
    default:
        return "???";
    }
}


/**
 *  Prints an uint vector into buffer, as "< 1 2 3 >".
 *  Returns the written length, or -1 if the buffer is too small (output is truncated).
 */
HLOG_API int
hlog_sprint_vec_uint(uint32_t size, const uint32_t * vec, char * buffer, size_t buffer_size)
{
    if (buffer == NULL || buffer_size == 0) {
        return -1;
    }

    size_t written = 0;
    int rc = snprintf(buffer, buffer_size, "<");

    for (uint32_t i = 0; rc >= 0 && i < size; i ++) {
        written += (size_t) rc;
        if (written >= buffer_size) {
            return -1;
        }
        rc = snprintf(buffer + written, buffer_size - written, " " HLOG_FMT_UINT, vec[i]);
    }

    if (rc < 0) {
        return -1;
    }
    written += (size_t) rc;
    if (written >= buffer_size) {
        return -1;
    }

    rc = snprintf(buffer + written, buffer_size - written, " >");
    if (rc < 0 || written + (size_t) rc >= buffer_size) {
        return -1;
    }

    return (int) (written + (size_t) rc);
}



#if HLOG_THREAD_SDL
/**
 *	Converts a wide-string to a utf8 string.
 */
HLOG_API int
hlog_wchar_to_utf8(const wchar_t * const string, char * const buffer, size_t buffer_count) {
    char * const new_string = SDL_iconv_wchar_utf8(string);
    if (new_string == NULL) {
        return - 1;
    }

    const size_t length = strnlen(new_string, buffer_count);
    strncpy(buffer, new_string, buffer_count);
    SDL_free((void *) new_string);

    return (int) length;
}
#elif HLOG_THREAD_PTHREAD
HLOG_API int
hlog_wchar_to_utf8(const wchar_t * const string, char * const buffer, size_t buffer_count)
{
    const size_t length = wcstombs(buffer, string, buffer_count);

    if (length == (size_t) -1) {
        return -1;
    }

    if (length < buffer_count) {
        buffer[length] = '\0';
    }

    return (int) length;
}
#endif


#if HLOG_MULTITHREAD
HLOG_API void 
hlog_set_thread_name_w(const wchar_t * const name)
{
    const int rc = hlog_wchar_to_utf8(name, __thread_name, THREAD_NAME_MAX);

    if (rc <= 0) {
        strncpy(__thread_name, "unnamed", THREAD_NAME_MAX);
    }
}


HLOG_API const char * 
hlog_get_thread_name(void)
{
    return __thread_name;
}
#endif 



