/**
 * The Slate library
 *
 * This file is distributed under the MIT License. See LICENSE for details.
 */

#include <stdint.h>

#include "attractor.h"
#include "helpers.h"
#include "../src/slate-generic.h"

#define REF_KEYS 3000

// Doubles every value in place through the reference `slate_each` passes.
static int ref_double(const char* key, uint32_t key_length, void** value, void* data) {
    (void)key;
    (void)key_length;
    (void)data;

    *value = SLATE_FROM_INT(SLATE_TO_INT(*value) * 2);

    return 0;
}

// Releases every owned value, then asks for its entry to be deleted.
static int ref_release(const char* key, uint32_t key_length, void** value, void* data) {
    (void)key;
    (void)key_length;
    (void)data;

    test_free(*value);

    return 1;
}

ATT_TEST(ref) {
    slate_s map;
    void** ref = NULL;
    void* value = NULL;
    int dummy = 0;

    slate(&map);

    ATT_ASSERT(slate_ref(NULL, "key", &ref), SLATE_ERROR_INVALID, "a NULL map is invalid");
    ATT_ASSERT(slate_ref(&map, NULL, &ref), SLATE_ERROR_INVALID, "a NULL key is invalid");
    ATT_ASSERT(slate_ref(&map, "key", NULL), SLATE_ERROR_INVALID, "a NULL ref is invalid");
    ATT_ASSERT(slate_ref_bytes(NULL, &dummy, 1, &ref), SLATE_ERROR_INVALID,
        "a NULL map is invalid for bytes");
    ATT_ASSERT(slate_ref_bytes(&map, NULL, 1, &ref), SLATE_ERROR_INVALID,
        "a NULL key is invalid for bytes");
    ATT_ASSERT(slate_ref_i64(NULL, 1, &ref), SLATE_ERROR_INVALID,
        "a NULL map is invalid for signed keys");
    ATT_ASSERT(slate_ref_i64(&map, 1, NULL), SLATE_ERROR_INVALID,
        "a NULL ref is invalid for signed keys");
    ATT_ASSERT(slate_ref_u64(NULL, 1, &ref), SLATE_ERROR_INVALID,
        "a NULL map is invalid for unsigned keys");
    ATT_ASSERT(slate_ref_u64(&map, 1, NULL), SLATE_ERROR_INVALID,
        "a NULL ref is invalid for unsigned keys");
    ATT_ASSERT(slate_length(&map), 0, "invalid calls insert nothing");

    ATT_ASSERT(slate_ref(&map, "key", &ref), SLATE_INSERTED, "a missing key is inserted");
    ATT_ASSERT_TRUE(ref != NULL, "the reference is set");
    ATT_ASSERT_TRUE(*ref == NULL, "a new entry starts with a NULL value");
    ATT_ASSERT(slate_length(&map), 1, "the inserted key is counted");

    *ref = SLATE_FROM_INT(42);
    ATT_ASSERT(slate_get(&map, "key", &value), SLATE_OK, "the referenced key is found");
    ATT_ASSERT(SLATE_TO_INT(value), 42, "a write through the reference reaches the map");

    ref = NULL;
    ATT_ASSERT(slate_ref(&map, "key", &ref), SLATE_OK, "an existing key is not inserted again");
    ATT_ASSERT(SLATE_TO_INT(*ref), 42, "the reference reads the stored value");
    ATT_ASSERT(slate_length(&map), 1, "referencing an existing key adds nothing");

    ATT_ASSERT(slate_ref_bytes(&map, "", 0, &ref), SLATE_INSERTED, "an empty key is inserted");
    ATT_ASSERT(slate_ref_i64(&map, -7, &ref), SLATE_INSERTED, "a signed key is inserted");
    ATT_ASSERT(slate_ref_u64(&map, 7, &ref), SLATE_INSERTED, "an unsigned key is inserted");
    ATT_ASSERT(slate_length(&map), 4, "each keyspace gets its own entry");

    // A failed insert leaves the map and the caller's reference unchanged.
    ref = NULL;
    test_alloc_fail_at(1);
    ATT_ASSERT(slate_ref(&map, "a key longer than inline", &ref), SLATE_ERROR_ALLOC,
        "a failed key copy is reported");
    test_alloc_fail_at(0);
    ATT_ASSERT_TRUE(ref == NULL, "a failed insert leaves the reference untouched");
    ATT_ASSERT(slate_length(&map), 4, "a failed insert adds nothing");
    ATT_ASSERT(test_check(&map), 0, "a failed insert leaves the map sound");

    ATT_ASSERT_NE(slate_free(&map), SLATE_ERROR_INVALID, "freeing the map works");
}

ATT_TEST(ref_counter) {
    slate_s map;
    int failed = 0;

    slate(&map);

    // Count every key three times, crossing growth and table splits on the first pass.
    for(int pass = 0; pass < 3; ++pass) {
        for(int i = 0; i < REF_KEYS; ++i) {
            void** ref = NULL;
            int result = slate_ref_i64(&map, i, &ref);

            failed += result != (pass == 0 ? SLATE_INSERTED : SLATE_OK);
            *ref = SLATE_FROM_INT(SLATE_TO_INT(*ref) + 1);
        }
    }

    ATT_ASSERT(failed, 0, "the first pass inserts and later passes find every key");
    ATT_ASSERT(slate_length(&map), REF_KEYS, "every key is counted once");
    ATT_ASSERT(test_check(&map), 0, "the map is sound after splits");

    for(int i = 0; i < REF_KEYS; ++i) {
        void* value = NULL;

        failed += slate_get_i64(&map, i, &value) != SLATE_OK || SLATE_TO_INT(value) != 3;
    }

    ATT_ASSERT(failed, 0, "every counter reached 3");

    // The generic macro dispatches on the key type.
    void** ref = NULL;

    ATT_ASSERT(SLATE_REF(&map, 5, &ref), SLATE_OK, "the generic ref finds an integer key");
    ATT_ASSERT(SLATE_TO_INT(*ref), 3, "the generic ref reads the counter");
    ATT_ASSERT(SLATE_REF(&map, "five", &ref), SLATE_INSERTED,
        "the generic ref inserts a string key");
    ATT_ASSERT(SLATE_REF(&map, 5u, &ref), SLATE_INSERTED,
        "the generic ref inserts an unsigned key");

    ATT_ASSERT_NE(slate_free(&map), SLATE_ERROR_INVALID, "freeing the map works");
}

ATT_TEST(set_previous) {
    slate_s map;
    void* previous = SLATE_FROM_INT(-1);

    slate(&map);

    ATT_ASSERT(slate_set(&map, "key", SLATE_FROM_INT(1), &previous), SLATE_OK, "a new key is set");
    ATT_ASSERT_TRUE(previous == NULL, "a new key has no previous value");

    ATT_ASSERT(slate_set(&map, "key", SLATE_FROM_INT(2), &previous), SLATE_OK, "a key is replaced");
    ATT_ASSERT(SLATE_TO_INT(previous), 1, "the replaced value is returned");

    ATT_ASSERT(SLATE_SET(&map, "key", SLATE_FROM_INT(3), &previous), SLATE_OK,
        "the generic set replaces a key");
    ATT_ASSERT(SLATE_TO_INT(previous), 2, "the generic set returns the replaced value");

    ATT_ASSERT(slate_set_i64(&map, -1, SLATE_FROM_INT(4), &previous), SLATE_OK,
        "a signed key is set");
    ATT_ASSERT(slate_set_i64(&map, -1, SLATE_FROM_INT(5), &previous), SLATE_OK,
        "a signed key is replaced");
    ATT_ASSERT(SLATE_TO_INT(previous), 4, "the replaced signed value is returned");

    ATT_ASSERT(slate_set_u64(&map, 1, SLATE_FROM_UINT(6), &previous), SLATE_OK,
        "an unsigned key is set");
    ATT_ASSERT(slate_set_u64(&map, 1, SLATE_FROM_UINT(7), &previous), SLATE_OK,
        "an unsigned key is replaced");
    ATT_ASSERT(SLATE_TO_UINT(previous), 6, "the replaced unsigned value is returned");

    // Errors leave previous untouched.
    previous = SLATE_FROM_INT(-1);
    ATT_ASSERT(slate_set(NULL, "key", SLATE_FROM_INT(8), &previous), SLATE_ERROR_INVALID,
        "a NULL map is invalid");
    ATT_ASSERT(slate_set_bytes(&map, NULL, 0, SLATE_FROM_INT(8), &previous), SLATE_ERROR_INVALID,
        "a NULL key is invalid");
    test_alloc_fail_at(1);
    ATT_ASSERT(slate_set(&map, "a key longer than inline", SLATE_FROM_INT(8), &previous),
        SLATE_ERROR_ALLOC, "a failed key copy is reported");
    test_alloc_fail_at(0);
    ATT_ASSERT(SLATE_TO_INT(previous), -1, "a failed set leaves previous untouched");
    ATT_ASSERT(slate_length(&map), 3, "a failed set adds nothing");

    ATT_ASSERT_NE(slate_free(&map), SLATE_ERROR_INVALID, "freeing the map works");
}

ATT_TEST(delete_value) {
    slate_s map;
    void* value = NULL;

    slate(&map);

    slate_set(&map, "key", SLATE_FROM_INT(1), NULL);
    slate_set_i64(&map, -1, SLATE_FROM_INT(2), NULL);
    slate_set_u64(&map, 1, SLATE_FROM_UINT(3), NULL);
    slate_set_bytes(&map, "b\0y", 3, SLATE_FROM_INT(4), NULL);

    ATT_ASSERT(slate_delete(&map, "key", &value), SLATE_OK, "a string key is deleted");
    ATT_ASSERT(SLATE_TO_INT(value), 1, "the removed string value is returned");
    ATT_ASSERT(slate_delete_i64(&map, -1, &value), SLATE_OK, "a signed key is deleted");
    ATT_ASSERT(SLATE_TO_INT(value), 2, "the removed signed value is returned");
    ATT_ASSERT(SLATE_DELETE(&map, 1u, &value), SLATE_OK, "the generic delete removes a key");
    ATT_ASSERT(SLATE_TO_UINT(value), 3, "the generic delete returns the removed value");
    ATT_ASSERT(slate_delete_bytes(&map, "b\0y", 3, &value), SLATE_OK, "a bytes key is deleted");
    ATT_ASSERT(SLATE_TO_INT(value), 4, "the removed bytes value is returned");

    value = SLATE_FROM_INT(-1);
    ATT_ASSERT(slate_delete(&map, "key", &value), SLATE_ERROR_NOT_FOUND,
        "a missing key is not found");
    ATT_ASSERT(SLATE_TO_INT(value), -1, "a missing key leaves the value untouched");
    ATT_ASSERT(slate_delete(NULL, "key", &value), SLATE_ERROR_INVALID, "a NULL map is invalid");
    ATT_ASSERT(slate_length(&map), 0, "every key is gone");

    ATT_ASSERT_NE(slate_free(&map), SLATE_ERROR_INVALID, "freeing the map works");
}

ATT_TEST(each_writes_values) {
    slate_s map;
    int failed = 0;

    slate(&map);

    for(int i = 0; i < REF_KEYS; ++i) {
        failed += slate_set_i64(&map, i, SLATE_FROM_INT(i), NULL) != SLATE_OK;
    }

    ATT_ASSERT(failed, 0, "every key is set");
    ATT_ASSERT(slate_each(&map, ref_double, NULL), SLATE_OK, "the iteration completes");

    for(int i = 0; i < REF_KEYS; ++i) {
        void* value = NULL;

        failed += slate_get_i64(&map, i, &value) != SLATE_OK
            || SLATE_TO_INT(value) != (intptr_t)i * 2;
    }

    ATT_ASSERT(failed, 0, "every value was rewritten in place");
    ATT_ASSERT(test_check(&map), 0, "writing values keeps the map sound");

    // Owned values are released by the delete_if predicate before their entry goes.
    int64_t live = test_alloc_live();

    for(int i = 0; i < REF_KEYS; ++i) {
        void* previous = NULL;

        failed += slate_set_i64(&map, i, test_malloc(8), &previous) != SLATE_OK;
        failed += previous != SLATE_FROM_INT((intptr_t)i * 2);
    }

    ATT_ASSERT(failed, 0, "every owned value replaces a counter");
    ATT_ASSERT(test_alloc_live(), live + REF_KEYS, "every owned value is alive");
    ATT_ASSERT(slate_delete_if(&map, ref_release, NULL), SLATE_OK, "every entry is deleted");
    ATT_ASSERT(test_alloc_live(), live, "every owned value was released");
    ATT_ASSERT(slate_length(&map), 0, "the map is empty");

    ATT_ASSERT_NE(slate_free(&map), SLATE_ERROR_INVALID, "freeing the map works");
}
