/** @file       <hlog.h>
 *  @brief		Defines the logging system.
 *  @details    Originated from the HPTD project.
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/

#if ! defined(__PUBLIC_HLOG_HEADER_FILE__)
#define __PUBLIC_HLOG_HEADER_FILE__


#include <inttypes.h>
#include <stdarg.h>
#include <wchar.h>


#if defined(__cplusplus)
#define HLOG_API    extern "C"

#else
#define HLOG_API

#endif



/*
 *
 *	Module
 *
 */

typedef struct hlog_rgb {
    uint8_t r, g, b;
} HLogRGB;


#if ! defined(HLOG_MODULE_NAME)
#define HLOG_MODULE_NAME	"(No module)"
#endif


#if ! defined(HLOG_MODULE_COLOR)
#define HLOG_MODULE_COLOR	{ 40, 40, 40 }
#endif


#if defined(__cplusplus)
#define __HLOG_MODULE_COLOR	HLogRGB HLOG_MODULE_COLOR

#else
#define __HLOG_MODULE_COLOR	(struct hlog_rgb) HLOG_MODULE_COLOR

#endif








/*
 * 
 *	Custom format
 * 
 */

#include <ansi-esc.h>

#define HLOG_FMT_INT		AEC_FG_L(85, 139, 110)		"%d"		_AEC_RESET // jungle teal
#define HLOG_FMT_UINT		AEC_FG_L(85, 139, 110)		"%u"		_AEC_RESET // jungle teal
#define HLOG_FMT_UINT64		AEC_FG_L(85, 139, 110)		"%zu"		_AEC_RESET // jungle teal
#define HLOG_FMT_FLOAT		AEC_FG_L(85, 139, 110)		"%f"		_AEC_RESET // jungle teal
#define HLOG_FMT_DOUBLE		AEC_FG_L(85, 139, 110)		"%lf"		_AEC_RESET // jungle teal
#define HLOG_FMT_STRING3	AEC_FG_L(85, 139, 110)	    "%s"	    _AEC_RESET
#define HLOG_FMT_NUMBER(FMT_)   AEC_FG_L(85, 139, 110) FMT_ _AEC_RESET
#define HLOG_FMT_UINT_F(SIZE_)		AEC_FG_L(85, 139, 110)		"%" #SIZE_ "u"		_AEC_RESET


#define HLOG_FMT_V2F        "<" HLOG_FMT_FLOAT ", " HLOG_FMT_FLOAT ">"

#define HLOG_FMT_RC         AEC_FG_L(85, 110, 139)		"%+d"		_AEC_RESET

#define HLOG_FMT_PTR		AEC_FG_L(105, 77, 117)		"x%p"		_AEC_RESET
#define HLOG_FMT_UID		AEC_FG_L(27, 82, 153)		"ID:#%zu"	_AEC_RESET
#define HLOG_FMT_INDEX		AEC_FG_L(27, 82, 153)		"i%zu"	    _AEC_RESET
#define HLOG_FMT_STRING		AEC_FG_L(213, 122, 102)		"\"%s\""	_AEC_RESET
#define HLOG_FMT_STRING2	AEC_FG_L(213, 122, 102)	    "%s"	    _AEC_RESET




enum HLOG_DIRECTION {
    HLOG_DIRECTION_SOUTH,
    HLOG_DIRECTION_SOUTH_EAST,
    HLOG_DIRECTION_EAST,
    HLOG_DIRECTION_NORTH_EAST,
    HLOG_DIRECTION_NORTH,
    HLOG_DIRECTION_NORTH_WEST,
    HLOG_DIRECTION_WEST,
    HLOG_DIRECTION_SOUTH_WEST,
};

HLOG_API const char * __hlog_string_dir(enum HLOG_DIRECTION _Direction);
#define HLOG_STRING_DIR(_Direction)     __hlog_string_dir(_Direction)








/*
 * 
 *	Logging
 * 
 */

typedef enum hlog_level {
	HLOG_LEVEL_INFO		= 0x0001,
	HLOG_LEVEL_WARNING	= 0x0002,
	HLOG_LEVEL_ERROR	= 0x0004,
	HLOG_LEVEL_FATAL	= 0x0008,
	HLOG_LEVEL_DEBUG	= 0x0010,
	HLOG_LEVEL_TRACE	= 0x0020,
} HLogLevel;


typedef struct _hlog_message_context {
	HLogLevel		level;
	uint32_t		sound;
	

	const char *	module_name;
	HLogRGB			module_color;

	const char *	function_name;
	const char *	src_filename;
	uint32_t		line;

	int64_t			time;
} _HLogMsgContext;



HLOG_API void __hlog(_HLogMsgContext _MessageContext, const char * _FormatMsg, ...);



#if defined(__cplusplus)
#define hlog(_Level, _FormatMsg, ...)			\
	__hlog(_HLogMsgContext{					    \
		.level			= _Level,				\
		.sound          = 0,                    \
		.module_name	= HLOG_MODULE_NAME,		\
		.module_color	= __HLOG_MODULE_COLOR,	\
		.function_name	= __func__,				\
		.src_filename	= __FILE__,				\
		.line			= __LINE__,				\
		.time           = 0,                    \
	}, _FormatMsg __VA_OPT__(,) __VA_ARGS__)


#else
#define hlog(_Level, _FormatMsg, ...)			\
	__hlog((_HLogMsgContext) {					\
		.level			= _Level,				\
		.sound          = 0,                    \
		.module_name	= HLOG_MODULE_NAME,		\
		.module_color	= __HLOG_MODULE_COLOR,	\
		.function_name	= __func__,				\
		.src_filename	= __FILE__,				\
		.line			= __LINE__,				\
	}, _FormatMsg __VA_OPT__(,) __VA_ARGS__)

#endif



/*
 * 
 *	API
 * 
 */

HLOG_API int			hlog_init(const char * application_name);
HLOG_API void			hlog_exit(void);

HLOG_API void			hlog_set_thread_name_w(const wchar_t * name);
HLOG_API const char *	hlog_get_thread_name(void);

HLOG_API int			hlog_wchar_to_utf8(const wchar_t * const string, char * const buffer, size_t buffer_count);

HLOG_API int			hlog_sprint_vec_uint(uint32_t size, const uint32_t * vec, char * buffer, size_t buffer_size);


#if defined(HLOG_DEACTIVATE)
#define hlog_info(_FormatMsg, ...)
#define hlog_warning(_FormatMsg, ...)
#define hlog_error(_FormatMsg, ...)         fprintf(stderr, _FormatMsg __VA_OPT__(,) __VA_ARGS__)
#define hlog_fatal(_FormatMsg, ...)         fprintf(stderr, _FormatMsg __VA_OPT__(,) __VA_ARGS__)
#define hlog_debug(_FormatMsg, ...)
#define hlog_trace(_FormatMsg, ...)

#else

#define hlog_info(_FormatMsg, ...)			hlog(HLOG_LEVEL_INFO, _FormatMsg, __VA_ARGS__)
#define hlog_warning(_FormatMsg, ...)		hlog(HLOG_LEVEL_WARNING, _FormatMsg, __VA_ARGS__)
#define hlog_error(_FormatMsg, ...)			hlog(HLOG_LEVEL_ERROR, _FormatMsg, __VA_ARGS__)
#define hlog_fatal(_FormatMsg, ...)			hlog(HLOG_LEVEL_FATAL, _FormatMsg, __VA_ARGS__)

#define hlog_debug(_FormatMsg, ...)			hlog(HLOG_LEVEL_DEBUG, _FormatMsg, __VA_ARGS__)
#define hlog_trace(_FormatMsg, ...)			hlog(HLOG_LEVEL_TRACE, _FormatMsg, __VA_ARGS__)

#endif


#endif // ! defined(__PUBLIC_HLOG_HEADER_FILE__)

