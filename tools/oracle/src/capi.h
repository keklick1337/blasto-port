#pragma once

// C interface of the oracle, used by tools/oracle/oracle.py. Functions return 0 on success unless they say otherwise;
// oracle_error() describes the last failure.

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct oracle_machine oracle_machine;
typedef int (*oracle_hook)(void* user);  // return 1 to replace the function, 0 to run it

#ifdef _WIN32
#define ORACLE_API __declspec(dllexport)
#else
#define ORACLE_API __attribute__((visibility("default")))
#endif

ORACLE_API oracle_machine* oracle_create(const char* disc, int draw, int analog_pad, int verbose);  // null on failure
ORACLE_API void oracle_destroy(oracle_machine*);
ORACLE_API const char* oracle_error(void);
ORACLE_API int oracle_boot(oracle_machine*, const char* exe);
ORACLE_API int oracle_start_level(oracle_machine*, int level, const char* exe);
ORACLE_API int oracle_level_id(const char* name);
ORACLE_API const char* oracle_level_name(int id);            // null: no such level
ORACLE_API int oracle_run(oracle_machine*, uint32_t ticks);  // 0 done, 1 stopped by a hook, 2 program ended, -1 fault
ORACLE_API uint32_t oracle_ticks(oracle_machine*);
ORACLE_API const char* oracle_exe(oracle_machine*);  // the program that runs now
ORACLE_API uint32_t oracle_game(oracle_machine*);    // *D_800CDC9C; 0 before it exists and in the front end
ORACLE_API void oracle_input(oracle_machine*, uint16_t buttons, int lx, int ly, int rx, int ry);
ORACLE_API int oracle_input_script(oracle_machine*, const char* text);
ORACLE_API int oracle_read(oracle_machine*, uint32_t address, void* out, uint32_t size);
ORACLE_API int oracle_write(oracle_machine*, uint32_t address, const void* in, uint32_t size);
ORACLE_API uint32_t oracle_alloc(oracle_machine*, uint32_t size);  // 0 when the test area is full
ORACLE_API void oracle_alloc_reset(oracle_machine*);
ORACLE_API int oracle_call(oracle_machine*, uint32_t function, const uint32_t* args, int count, uint32_t* v0,
                           uint32_t* v1);
ORACLE_API int oracle_hook_add(oracle_machine*, uint32_t address, oracle_hook, void* user);  // hook id
ORACLE_API void oracle_hook_remove(oracle_machine*, int id);
ORACLE_API uint32_t oracle_arg(oracle_machine*, int index);
ORACLE_API void oracle_result(oracle_machine*, uint32_t v0);
ORACLE_API void oracle_stop(oracle_machine*);
ORACLE_API uint32_t* oracle_registers(oracle_machine*);
ORACLE_API uint32_t oracle_gte(oracle_machine*, int control, int index);
ORACLE_API void oracle_gte_set(oracle_machine*, int control, int index, uint32_t value);
ORACLE_API void oracle_gte_command(oracle_machine*, uint32_t command);
ORACLE_API int oracle_save(oracle_machine*, const char* path);
ORACLE_API int oracle_load(oracle_machine*, const char* path);
ORACLE_API int oracle_mark(oracle_machine*, int slot);    // snapshot in memory
ORACLE_API int oracle_rewind(oracle_machine*, int slot);  // back to it
ORACLE_API uint32_t oracle_address(oracle_machine*, const char* name);
ORACLE_API uint32_t oracle_relocate(oracle_machine*, uint32_t blasto_address);
ORACLE_API const char* oracle_name(oracle_machine*, uint32_t address);
ORACLE_API const char* oracle_backtrace(oracle_machine*);
ORACLE_API const char* oracle_trace(oracle_machine*);
ORACLE_API void oracle_trace_full(oracle_machine*, int full);  // with every known field of every actor
// All fields of the structure ("Actor", "GameState", ...) at an address as a JSON object; names as in fields.def.
ORACLE_API const char* oracle_fields(oracle_machine*, const char* structure, uint32_t address);
// [[structure, name, type, offset, count], ...]; type as in enum FieldType.
ORACLE_API const char* oracle_field_list(void);
ORACLE_API int oracle_picture(oracle_machine*, const char* path, int displayed);
ORACLE_API const uint16_t* oracle_vram(oracle_machine*);

#ifdef __cplusplus
}
#endif
