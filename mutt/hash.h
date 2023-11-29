/**
 * @file
 * Hash Table data structure
 *
 * @authors
 * Copyright (C) 2017-2023 Richard Russon <rich@flatcap.org>
 *
 * @copyright
 * This program is free software: you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation, either version 2 of the License, or (at your option) any later
 * version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef MUTT_MUTT_HASH_H
#define MUTT_MUTT_HASH_H

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include "array.h"

/**
 * struct HashKey - The data item stored in a HashElem
 */
struct HashKey
{
  const char *strkey;  ///< String key
  unsigned int intkey; ///< Integer key
};

/**
 * struct HashElem - The item stored in a Hash Table
 */
struct HashElem
{
  int type;              ///< Type of data stored in Hash Table, e.g. #DT_STRING
  struct HashKey key;     ///< Key representing the data
  void *data;            ///< User-supplied data
  struct HashElem *next; ///< Linked List
};
ARRAY_HEAD(HashElemArray, struct HashElem *);

/**
 * @defgroup hash_hdata_free_api Hash Data Free API
 *
 * Prototype for Hash Destructor callback function
 *
 * @param type Hash Type
 * @param obj  Object to free
 * @param data Data associated with the Hash
 *
 * @pre obj is not NULL
 */
typedef void (*hash_hdata_free_t)(int type, void *obj, intptr_t data);

/**
 * @defgroup hash_gen_hash_api Hash Generator API
 *
 * Prototype for a Key hashing function
 *
 * @param key       Key to hash
 * @param num_elems Number of elements in the Hash Table
 *
 * Turn a Key (a string or an integer) into a hash id.
 * The hash id will be a number between 0 and (num_elems-1).
 */
typedef size_t (*hash_gen_hash_t)(struct HashKey key, size_t num_elems);

/**
 * @defgroup hash_cmp_key_api Hash Table Compare API
 *
 * Prototype for a function to compare two Hash keys
 *
 * @param a First key to compare
 * @param b Second key to compare
 * @retval -1 a precedes b
 * @retval  0 a and b are identical
 * @retval  1 b precedes a
 *
 * This works like `strcmp()`.
 */
typedef int (*hash_cmp_key_t)(struct HashKey a, struct HashKey b);

/**
 * struct HashTable - A Hash Table
 *
 * @note The number of actual elements in the HashTable isn't recorded.
 */
struct HashTable
{
  size_t num_elems;             ///< Number of buckets in the Hash Table
  bool strdup_keys : 1;         ///< if set, the key->strkey is strdup()'d
  bool allow_dups  : 1;         ///< if set, duplicate keys are allowed
  struct HashElem **table;      ///< Array of Hash keys
  hash_gen_hash_t gen_hash;     ///< Function to generate hash id from the key
  hash_cmp_key_t cmp_key;       ///< Function to compare two Hash keys
  intptr_t hdata;               ///< Data to pass to the hdata_free() function
  hash_hdata_free_t hdata_free; ///< Function to free a Hash element
};

/**
 * enum HashFlag - Flags for mutt_hash_new(), e.g. #MUTT_HASH_STRCASECMP
 */
enum HashFlag
{
  MUTT_HASH_NONE        =       0,  ///< No flags are set
  MUTT_HASH_STRCASECMP  = 1U << 0,  ///< use strcasecmp() to compare keys
  MUTT_HASH_STRDUP_KEYS = 1U << 1,  ///< make a copy of the keys
  MUTT_HASH_ALLOW_DUPS  = 1U << 2,  ///< allow duplicate keys to be inserted
};
typedef uint8_t HashFlags;

// Set up
void              mutt_hash_free          (struct HashTable **ptr);
struct HashTable *mutt_hash_int_new       (size_t num_elems, HashFlags flags);
struct HashTable *mutt_hash_new           (size_t num_elems, HashFlags flags);
void              mutt_hash_set_destructor(struct HashTable *table, hash_hdata_free_t fn, intptr_t fn_data);

// Manipulate string HashTable
void              mutt_hash_delete        (      struct HashTable *table, const char *strkey, const void *data);
void              mutt_hash_delete_n      (      struct HashTable *table, const char *strkey, int keylen, const void *data);
void *            mutt_hash_find          (const struct HashTable *table, const char *strkey);
void *            mutt_hash_find_n        (const struct HashTable *table, const char *strkey, int keylen);
struct HashElem * mutt_hash_find_bucket   (const struct HashTable *table, const char *strkey);
struct HashElem * mutt_hash_find_bucket_n (const struct HashTable *table, const char *strkey, int keylen);
struct HashElem * mutt_hash_find_elem     (const struct HashTable *table, const char *strkey);
struct HashElem * mutt_hash_find_elem_n   (const struct HashTable *table, const char *strkey, int keylen);
struct HashElem * mutt_hash_insert        (      struct HashTable *table, const char *strkey, void *data);
struct HashElem * mutt_hash_insert_n      (      struct HashTable *table, const char *strkey, int keylen, void *data);
struct HashElem * mutt_hash_typed_insert  (      struct HashTable *table, const char *strkey, int type, void *data);
struct HashElem * mutt_hash_typed_insert_n(      struct HashTable *table, const char *strkey, int keylen, int type, void *data);

// Manipulate int HashTable
void              mutt_hash_int_delete    (      struct HashTable *table, unsigned int intkey, const void *data);
void *            mutt_hash_int_find      (const struct HashTable *table, unsigned int intkey);
struct HashElem * mutt_hash_int_insert    (      struct HashTable *table, unsigned int intkey, void *data);

/**
 * struct HashWalkState - Cursor to iterate through a Hash Table
 */
struct HashWalkState
{
  size_t index;          ///< Current position in table
  struct HashElem *last; ///< Current element in linked list
};

struct HashElem *mutt_hash_walk(const struct HashTable *table, struct HashWalkState *state);

#endif /* MUTT_MUTT_HASH_H */

