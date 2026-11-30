/**
 * The Slate library
 *
 * This file is distributed under the MIT License. See LICENSE for details.
 */

#include <stdio.h>
#include <string.h>

#include "attractor.h"
#include "helpers.h"
#include "../src/slate.h"

#define INLINE_KEYS 3000

// Counts the visited keys whose bytes are not followed by a NUL.
static int inline_check_nul(const char* key, uint32_t key_length, void** value, void* data) {
    (void)value;

    if(key[key_length] != '\0') {
        ++*(int*)data;
    }

    return 0;
}

ATT_TEST(inline_allocations) {
    slate_s map;
    void* value = NULL;

    slate(&map);

    // The first insert allocates the directory and table; measure only what keys cost after that.
    ATT_ASSERT(slate_set(&map, "first", (void*)1, NULL), SLATE_OK, "a first key is inserted");

    int64_t live = test_alloc_live();

    ATT_ASSERT(slate_set(&map, "elevenbytes", (void*)2, NULL), SLATE_OK,
        "an 11-byte key is inserted");
    ATT_ASSERT(test_alloc_live(), live, "an 11-byte key is stored without an allocation");
    ATT_ASSERT(slate_set_u64(&map, 42, (void*)3, NULL), SLATE_OK, "an integer key is inserted");
    ATT_ASSERT(test_alloc_live(), live, "an integer key is stored without an allocation");
    ATT_ASSERT(slate_set(&map, "twelve bytes", (void*)4, NULL), SLATE_OK,
        "a 12-byte key is inserted");
    ATT_ASSERT(test_alloc_live(), live + 1, "a 12-byte key gets its own allocation");

    // An inline insert never reaches the allocator, so an armed failure cannot hit it.
    test_alloc_fail_at(1);
    ATT_ASSERT(slate_set(&map, "short", (void*)5, NULL), SLATE_OK,
        "an inline key ignores the allocator");
    ATT_ASSERT(test_alloc_failed(), 0, "an inline insert attempts no allocation");
    ATT_ASSERT(slate_set(&map, "a long key that needs the heap", (void*)6, NULL), SLATE_ERROR_ALLOC,
        "a heap key fails when its allocation fails");
    ATT_ASSERT(slate_get(&map, "a long key that needs the heap", NULL), SLATE_ERROR_NOT_FOUND,
        "a failed heap insert leaves the key absent");
    test_alloc_fail_at(0);

    ATT_ASSERT(slate_delete(&map, "twelve bytes", NULL), SLATE_OK, "a heap key is deleted");
    ATT_ASSERT(test_alloc_live(), live, "deleting a heap key frees its copy");
    ATT_ASSERT(slate_delete(&map, "elevenbytes", NULL), SLATE_OK, "an inline key is deleted");
    ATT_ASSERT(test_alloc_live(), live, "deleting an inline key frees nothing");
    ATT_ASSERT(slate_get(&map, "elevenbytes", &value), SLATE_ERROR_NOT_FOUND,
        "a deleted inline key is gone");
    ATT_ASSERT(test_check(&map), 0, "the map is sound");

    ATT_ASSERT_NE(slate_free(&map), SLATE_ERROR_INVALID, "the map is freed");
}

ATT_TEST(inline_boundary) {
    slate_s map;
    char key[16];
    int failed = 0;
    int missing_nul = 0;

    slate(&map);

    // Lengths 0 to 14 straddle the inline limit; each key is a prefix of the next.
    for(uint32_t length = 0; length < sizeof(key) - 1; ++length) {
        memset(key, 'a' + (int)length, length);

        if(slate_set_bytes(&map, key, length, SLATE_FROM_UINT(length + 1), NULL) != SLATE_OK) {
            ++failed;
        }
    }

    for(uint32_t length = 0; length < sizeof(key) - 1; ++length) {
        void* value = NULL;

        memset(key, 'a' + (int)length, length);

        if(slate_get_bytes(&map, key, length, &value) != SLATE_OK
            || value != SLATE_FROM_UINT(length + 1)) {
            ++failed;
        }
    }

    ATT_ASSERT(failed, 0, "keys on both sides of the inline limit round-trip");
    ATT_ASSERT(slate_each(&map, inline_check_nul, &missing_nul), SLATE_OK, "every key is visited");
    ATT_ASSERT(missing_nul, 0, "inline and heap keys are both NUL-terminated");
    ATT_ASSERT(test_check(&map), 0, "the map is sound");

    ATT_ASSERT_NE(slate_free(&map), SLATE_ERROR_INVALID, "the map is freed");
}

ATT_TEST(inline_structural) {
    slate_s map;
    slate_s copy;
    char key[48];
    int failed = 0;

    slate(&map);

    // Interleave inline integer keys with heap string keys through growth and splits.
    for(int i = 0; i < INLINE_KEYS; ++i) {
        snprintf(key, sizeof(key), "a key long enough for the heap %d", i);

        if(slate_set_u64(&map, (uint64_t)i, SLATE_FROM_UINT(i + 1), NULL) != SLATE_OK
            || slate_set(&map, key, SLATE_FROM_UINT(i + 1), NULL) != SLATE_OK) {
            ++failed;
        }
    }

    ATT_ASSERT(failed, 0, "mixed keys are inserted");
    ATT_ASSERT(test_check(&map), 0, "the map is sound after splits");

    // Leave tombstones, then rebuild so both key kinds move again.
    for(int i = 0; i < INLINE_KEYS; i += 2) {
        snprintf(key, sizeof(key), "a key long enough for the heap %d", i);

        if(slate_delete_u64(&map, (uint64_t)i, NULL) != SLATE_OK
            || slate_delete(&map, key, NULL) != SLATE_OK) {
            ++failed;
        }
    }

    ATT_ASSERT(failed, 0, "half the keys are deleted");
    ATT_ASSERT(slate_compact(&map), SLATE_OK, "the map compacts");
    ATT_ASSERT(slate_clone(&copy, &map), SLATE_OK, "the map clones");
    ATT_ASSERT(slate_free(&map), SLATE_OK, "the source is freed before the clone is read");

    for(int i = 0; i < INLINE_KEYS; ++i) {
        void* number = NULL;
        void* string = NULL;
        int expect = i % 2 ? SLATE_OK : SLATE_ERROR_NOT_FOUND;

        snprintf(key, sizeof(key), "a key long enough for the heap %d", i);

        if(slate_get_u64(&copy, (uint64_t)i, &number) != expect
            || slate_get(&copy, key, &string) != expect
            || (expect == SLATE_OK && (number != SLATE_FROM_UINT(i + 1) || string != number))) {
            ++failed;
        }
    }

    ATT_ASSERT(failed, 0, "the clone owns every surviving key of both kinds");
    ATT_ASSERT(slate_length(&copy), (uint64_t)INLINE_KEYS, "the clone holds the survivors");
    ATT_ASSERT(test_check(&copy), 0, "the clone is sound");

    ATT_ASSERT_NE(slate_free(&copy), SLATE_ERROR_INVALID, "the clone is freed");
}
