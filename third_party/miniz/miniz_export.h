#ifndef MINIZ_EXPORT_H
#define MINIZ_EXPORT_H

#ifdef MINIZ_STATIC_DEFINE
#  define MINIZ_EXPORT
#  define MINIZ_NO_EXPORT
#else
#  ifndef MINIZ_EXPORT
#    define MINIZ_EXPORT
#  endif
#  ifndef MINIZ_NO_EXPORT
#    define MINIZ_NO_EXPORT
#  endif
#endif

#ifndef MINIZ_DEPRECATED
#  define MINIZ_DEPRECATED
#endif

#endif /* MINIZ_EXPORT_H */
