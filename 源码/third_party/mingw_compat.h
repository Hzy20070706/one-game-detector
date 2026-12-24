#pragma once
// Names that the Windows SDK's tdh.h has and the MinGW-w64 one lacks.
#include <windows.h>
#include <evntrace.h>
#include <evntcons.h>
#include <tdh.h>
#include <condition_variable>
#include <mutex>
#include <shared_mutex>
#include <array>
#include <tuple>
#include <string>
enum KZN_TDH_IN_TYPE {
    TDH_INTYPE_NULL, TDH_INTYPE_UNICODESTRING, TDH_INTYPE_ANSISTRING, TDH_INTYPE_INT8, TDH_INTYPE_UINT8,
    TDH_INTYPE_INT16, TDH_INTYPE_UINT16, TDH_INTYPE_INT32, TDH_INTYPE_UINT32, TDH_INTYPE_INT64, TDH_INTYPE_UINT64,
    TDH_INTYPE_FLOAT, TDH_INTYPE_DOUBLE, TDH_INTYPE_BOOLEAN, TDH_INTYPE_BINARY, TDH_INTYPE_GUID, TDH_INTYPE_POINTER,
    TDH_INTYPE_FILETIME, TDH_INTYPE_SYSTEMTIME, TDH_INTYPE_SID, TDH_INTYPE_HEXINT32, TDH_INTYPE_HEXINT64,
    TDH_INTYPE_COUNTEDSTRING = 300, TDH_INTYPE_COUNTEDANSISTRING, TDH_INTYPE_REVERSEDCOUNTEDSTRING,
    TDH_INTYPE_REVERSEDCOUNTEDANSISTRING, TDH_INTYPE_NONNULLTERMINATEDSTRING, TDH_INTYPE_NONNULLTERMINATEDANSISTRING,
    TDH_INTYPE_UNICODECHAR, TDH_INTYPE_ANSICHAR, TDH_INTYPE_SIZET, TDH_INTYPE_HEXDUMP, TDH_INTYPE_WBEMSID
};
#define DecodingSourceTlg ((DECODING_SOURCE)3)
// In the SDK this is a union: for TraceLogging events the slot holds the event name's offset.
#define EventNameOffset ActivityIDNameOffset
#ifndef TEI_PROPERTY_NAME
inline PWSTR TEI_PROPERTY_NAME(const TRACE_EVENT_INFO* tei, const EVENT_PROPERTY_INFO* p) {
    return p->NameOffset ? (PWSTR)((PBYTE)tei + p->NameOffset) : nullptr;
}
#endif
#ifndef EVENT_FILTER_TYPE_EVENT_ID
#define EVENT_FILTER_TYPE_EVENT_ID 0x80000200
#endif
#ifndef EVENT_ENABLE_PROPERTY_IGNORE_KEYWORD_0
#define EVENT_ENABLE_PROPERTY_IGNORE_KEYWORD_0 0x00000010
#endif
#ifndef MAX_EVENT_FILTER_EVENT_ID_COUNT
#define MAX_EVENT_FILTER_EVENT_ID_COUNT 64
struct EVENT_FILTER_EVENT_ID { BOOLEAN FilterIn; UCHAR Reserved; USHORT Count; USHORT Events[ANYSIZE_ARRAY]; };
#endif
#include <cstddef>
static_assert(offsetof(TRACE_EVENT_INFO, EventPropertyInfoArray) == 112, "TRACE_EVENT_INFO layout");
static_assert(sizeof(EVENT_PROPERTY_INFO) == 24, "EVENT_PROPERTY_INFO layout");
static_assert(sizeof(EVENT_RECORD) == 112 && sizeof(EVENT_HEADER) == 80, "EVENT_RECORD layout");
static_assert(sizeof(ENABLE_TRACE_PARAMETERS) == 48 && offsetof(ENABLE_TRACE_PARAMETERS, EnableFilterDesc) == 32, "ENABLE_TRACE_PARAMETERS layout");
static_assert(sizeof(EVENT_FILTER_DESCRIPTOR) == 16, "EVENT_FILTER_DESCRIPTOR layout");
static_assert(offsetof(EVENT_TRACE_LOGFILEW, EventRecordCallback) == 424 && sizeof(EVENT_TRACE_LOGFILEW) == 448, "EVENT_TRACE_LOGFILEW layout");
static_assert(sizeof(EVENT_TRACE_PROPERTIES) == 120, "EVENT_TRACE_PROPERTIES layout");
