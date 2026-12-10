#pragma once

#ifdef __cplusplus
#define CS_EXTERN extern "C"
#else
#define CS_EXTERN extern
#endif
#if defined(_WIN32)
#if defined(CS16_INSTALLER)
#define CS_API CS_EXTERN
#elif defined(CS16_BUILD)
#define CS_API CS_EXTERN __declspec(dllexport)
#else
#define CS_API CS_EXTERN __declspec(dllimport)
#endif
#define CS_CALL __cdecl
#else
#define CS_API CS_EXTERN __attribute__((visibility("default")))
#define CS_CALL
#endif

// All lengths count bytes. Caller owns valid, disjoint buffers and count pointers.
// A sizing call uses output=NULL and cap=0. Output has no terminating NUL.
// 0 success, 1 arguments, 2 VDF syntax/schema, 3 list syntax,
// 4 insufficient capacity (counts available), 5 resource limit.
CS_API int CS_CALL cs16_merge(const char* vdf, unsigned vdf_len,
    const char* servers, unsigned servers_len, char* output, unsigned cap,
    unsigned* written, unsigned* favorites, unsigned* history);
CS_API unsigned CS_CALL cs16_abi_version(void);
