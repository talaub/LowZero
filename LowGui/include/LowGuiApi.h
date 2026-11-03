#ifndef LOW_GUI_EXPORT_H
#define LOW_GUI_EXPORT_H

#if defined(lowgui_BUILT_AS_STATIC) || defined(lowgui_BUILT_AS_STATIC)
/* Static library: no import/export decorations */
#define LOW_GUI_API
#if defined(__GNUC__) || defined(__clang__)
#define LOWGUI_NO_EXPORT __attribute__((visibility("hidden")))
#else
#define LOWGUI_NO_EXPORT
#endif

#else /* Shared library */

/* Windows family */
#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(lowgui_EXPORTS)
/* Building the DLL */
#define LOW_GUI_API __declspec(dllexport)
#else
/* Using the DLL */
#define LOW_GUI_API __declspec(dllimport)
#endif
#define LOWGUI_NO_EXPORT

/* Non-Windows (ELF/Mach-O) */
#else
#if defined(__GNUC__) || defined(__clang__)
#define LOW_GUI_API __attribute__((visibility("default")))
#define LOWGUI_NO_EXPORT __attribute__((visibility("hidden")))
#else
#define LOW_GUI_API
#define LOWGUI_NO_EXPORT
#endif
#endif

#endif /* shared vs static */

/* Deprecation helpers */
#ifndef LOWGUI_DEPRECATED
#if defined(_WIN32) || defined(__CYGWIN__)
#define LOWGUI_DEPRECATED __declspec(deprecated)
#elif defined(__GNUC__) || defined(__clang__)
#define LOWGUI_DEPRECATED __attribute__((deprecated))
#else
#define LOWGUI_DEPRECATED
#endif
#endif

#ifndef LOWGUI_DEPRECATED_EXPORT
#define LOWGUI_DEPRECATED_EXPORT LOW_GUI_API LOWGUI_DEPRECATED
#endif

#ifndef LOWGUI_DEPRECATED_NO_EXPORT
#define LOWGUI_DEPRECATED_NO_EXPORT LOWGUGUI_EXPORT LOWGUI_DEPRECATED
#endif

/* Optional global switch to drop deprecated APIs at compile time */
#if 0 /* DEFINE_NO_DEPRECATED */
#ifndef LOWGUI_NO_DEPRECATED
#define LOWGUI_NO_DEPRECATED
#endif
#endif

/* Backward-compat aliases */
#ifndef LOW_GUI_API
#define LOW_GUI_API LOW_GUI_API
#endif
#ifndef LOWGUI_NO_EXPORT
#define LOWGUI_NO_EXPORT LOWGUI_NO_EXPORT
#endif

#endif /* LOW_GUI_EXPORT_H */
