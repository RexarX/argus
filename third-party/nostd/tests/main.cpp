#include "check.hpp"

#include <stdio.h>

namespace test {

static int failures = 0;

void report_failure(const char *expression, const char *file, int line) noexcept {
    fprintf(stderr, "%s:%d: Check failed: %s\n", file, line, expression);
    failures += 1;
}

} // namespace test

void test_algorithm();
void test_any();
void test_aligned_alloc();
void test_array();
void test_binary_tree();
void test_dequeue();
void test_heap();
void test_linked_list();
void test_queue();
void test_red_black_tree();
void test_stack();
void test_allocator();
void test_arena();
void test_bump();
void test_common();
void test_offset();
void test_temporary_storage();
void test_chars();
void test_checked();
void test_string_view();
void test_slice();
void test_sort();
void test_filesystem();
void test_posix();
void test_windows();
void test_format();
void test_assert();
void test_defer();
void test_bit();
void test_bit_set();
void test_hash();
void test_hash_set();
void test_hash_table();
void test_math();
void test_meta();
void test_io();
void test_print();
void test_source_code_location();
void test_string();
void test_type_info();
void test_panic();
void test_parse();
void test_random();
void test_stack_trace();
void test_flat_pool();
void test_memory_debugger();
void test_virtual_memory();
void test_unicode();
void test_time();
void test_sleep();
void test_atomic();
void test_spin_lock();
void test_sync();
void test_thread();
void test_thread_pool();

int main() {
    test_algorithm();
    test_any();
    test_aligned_alloc();
    test_array();
    test_binary_tree();
    test_dequeue();
    test_heap();
    test_linked_list();
    test_queue();
    test_red_black_tree();
    test_stack();
    test_allocator();
    test_arena();
    test_bump();
    test_common();
    test_offset();
    test_temporary_storage();
    test_chars();
    test_checked();
    test_string_view();
    test_slice();
    test_sort();
    test_filesystem();
    test_posix();
    test_windows();
    test_format();
    test_assert();
    test_defer();
    test_bit();
    test_bit_set();
    test_hash();
    test_hash_set();
    test_hash_table();
    test_math();
    test_meta();
    test_io();
    test_print();
    test_source_code_location();
    test_string();
    test_type_info();
    test_panic();
    test_parse();
    test_random();
    test_stack_trace();
    test_flat_pool();
    test_memory_debugger();
    test_virtual_memory();
    test_unicode();
    test_time();
    test_sleep();
    test_atomic();
    test_spin_lock();
    test_thread();
    test_sync();
    test_thread_pool();
    return test::failures == 0 ? 0 : 1;
}
