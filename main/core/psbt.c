#include "psbt.h"
#include "key.h"
#include "settings.h"
#include "wallet.h"
#include <esp_log.h>
#include <stdio.h>
#include <string.h>
#include <wally_address.h>
#include <wally_bip32.h>
#include <wally_core.h>
#include <wally_descriptor.h>
#include <wally_map.h>
#include <wally_psbt_members.h>
#include <wally_script.h>
#include <wally_transaction.h>

static const char *TAG = "PSBT";

uint64_t psbt_get_input_value(const struct wally_psbt *psbt, size_t index) {
  struct wally_tx_output *utxo = NULL;
  uint64_t value = 0;

  if (wally_psbt_get_input_best_utxo_alloc(psbt, index, &utxo) == WALLY_OK &&
      utxo) {
    value = utxo->satoshi;
    wally_tx_output_free(utxo);
  }

  return value;
}

bool psbt_input_utxo_script(const struct wally_psbt *psbt, size_t input_i,
                            unsigned char *out, size_t out_cap,
                            size_t *out_len) {
  struct wally_tx_output *witness_utxo = NULL;
  if (wally_psbt_get_input_witness_utxo_alloc(psbt, input_i, &witness_utxo) ==
          WALLY_OK &&
      witness_utxo) {
    if (witness_utxo->script_len > out_cap) {
      wally_tx_output_free(witness_utxo);
      return false;
    }
    memcpy(out, witness_utxo->script, witness_utxo->script_len);
    *out_len = witness_utxo->script_len;
    wally_tx_output_free(witness_utxo);
    return true;
  }

  struct wally_tx *tx = NULL;
  if (wally_psbt_get_input_utxo_alloc(psbt, input_i, &tx) != WALLY_OK || !tx) {
    return false;
  }

  uint32_t prevout_index = 0;
  if (wally_psbt_get_input_output_index(psbt, input_i, &prevout_index) !=
          WALLY_OK ||
      prevout_index >= tx->num_outputs) {
    wally_tx_free(tx);
    return false;
  }

  size_t script_len = tx->outputs[prevout_index].script_len;
  if (script_len > out_cap) {
    wally_tx_free(tx);
    return false;
  }

  memcpy(out, tx->outputs[prevout_index].script, script_len);
  *out_len = script_len;
  wally_tx_free(tx);
  return true;
}

bool try_match_whitelist(const unsigned char *keypath, size_t keypath_len,
                         bool is_testnet, claim_t *claim_out) {
  if (keypath_len != 4 + 5 * 4)
    return false;

  ss_keypath_t kp;
  if (!ss_keypath_parse(keypath + 4, keypath_len - 4, &kp))
    return false;

  if (!ss_keypath_is_whitelisted(&kp, is_testnet))
    return false;

  claim_out->kind = CLAIM_WHITELIST;
  claim_out->whitelist.script = kp.script;
  claim_out->whitelist.purpose = kp.purpose;
  claim_out->whitelist.coin = kp.coin;
  claim_out->whitelist.account = kp.account;
  claim_out->whitelist.chain = kp.chain;
  claim_out->whitelist.index = kp.index;

  claim_out->derived_path_len = 5;
  for (size_t i = 0; i < 5; i++)
    claim_out->derived_path[i] = ss_u32_le(keypath + 4 + i * 4);

  return true;
}

bool try_match_registry(const unsigned char *keypath, size_t keypath_len,
                        size_t *cursor, claim_t *claim_out) {
  registry_entry_t *entry =
      registry_match_keypath(keypath, keypath_len, cursor);
  if (!entry)
    return false;

  size_t origin_len = entry->origin_path_len;
  uint32_t mp = ss_u32_le(keypath + 4 + origin_len * 4);
  uint32_t ix = ss_u32_le(keypath + 4 + (origin_len + 1) * 4);

  claim_out->kind = CLAIM_REGISTRY;
  claim_out->registry.entry = entry;
  claim_out->registry.multi_index = mp;
  claim_out->registry.child_num = ix;

  size_t total_depth = (keypath_len - 4) / 4;
  claim_out->derived_path_len = total_depth;
  for (size_t i = 0; i < total_depth; i++)
    claim_out->derived_path[i] = ss_u32_le(keypath + 4 + i * 4);

  return true;
}

bool claim_regenerate(const claim_t *claim, bool is_testnet,
                      expected_scripts_t *out) {
  if (!claim || !out)
    return false;
  memset(out, 0, sizeof(*out));

  if (claim->kind == CLAIM_WHITELIST) {
    return ss_scriptpubkey_with_redeem(
        claim->whitelist.script, claim->whitelist.account,
        claim->whitelist.chain, claim->whitelist.index, is_testnet, out->spk,
        &out->spk_len, out->redeem, &out->redeem_len);
  }

  /* CLAIM_REGISTRY: generate scripts from descriptor via libwally */
  registry_entry_t *e = claim->registry.entry;
  uint32_t mi = claim->registry.multi_index;
  uint32_t cn = claim->registry.child_num;

  /* depth=0 generation reuses the output buffer as workspace for the inner
   * script before hashing, so it needs max(inner_script_len, spk_len) bytes.
   * Use a 520-byte local buffer (P2SH redeem script max) then copy the SPK. */
  uint8_t spk_work[520];
  size_t spk_work_len = 0;
  if (wally_descriptor_to_script(e->desc, 0, 0, 0, mi, cn, 0, spk_work,
                                 sizeof(spk_work), &spk_work_len) != WALLY_OK)
    return false;
  if (spk_work_len > sizeof(out->spk))
    return false;
  memcpy(out->spk, spk_work, spk_work_len);
  out->spk_len = spk_work_len;

  size_t spk_type = 0;
  wally_scriptpubkey_get_type(out->spk, out->spk_len, &spk_type);

  if (spk_type == WALLY_SCRIPT_TYPE_P2WSH) {
    if (wally_descriptor_to_script(e->desc, 1, 0, 0, mi, cn, 0, out->witness,
                                   sizeof(out->witness),
                                   &out->witness_len) != WALLY_OK)
      return false;

  } else if (spk_type == WALLY_SCRIPT_TYPE_P2SH) {
    if (wally_descriptor_to_script(e->desc, 1, 0, 0, mi, cn, 0, out->redeem,
                                   sizeof(out->redeem),
                                   &out->redeem_len) != WALLY_OK)
      return false;

    /* sh(wsh(...)): if redeem is itself a P2WSH witness program,
     * depth=2 yields the inner witness script. */
    size_t redeem_type = 0;
    wally_scriptpubkey_get_type(out->redeem, out->redeem_len, &redeem_type);
    if (redeem_type == WALLY_SCRIPT_TYPE_P2WSH) {
      if (wally_descriptor_to_script(e->desc, 2, 0, 0, mi, cn, 0, out->witness,
                                     sizeof(out->witness),
                                     &out->witness_len) != WALLY_OK)
        return false;
    }
    /* sh(multi(...)): redeem is not P2WSH; out->witness_len stays 0. */
  }
  /* Other types (P2WPKH, P2TR, etc.): no inner scripts needed. */

  return true;
}

input_ownership_t psbt_classify_input(const struct wally_psbt *psbt, size_t i,
                                      bool is_testnet) {
  input_ownership_t result = {0};

  unsigned char utxo_script[34];
  size_t utxo_script_len = 0;
  if (!psbt_input_utxo_script(psbt, i, utxo_script, sizeof(utxo_script),
                              &utxo_script_len))
    return result;

  unsigned char our_fp[BIP32_KEY_FINGERPRINT_LEN];
  if (!key_get_fingerprint(our_fp))
    return result;

  size_t keypaths_size = 0;
  wally_psbt_get_input_keypaths_size(psbt, i, &keypaths_size);

  bool seen_our_fp = false;

  for (size_t j = 0; j < keypaths_size; j++) {
    unsigned char keypath[MAX_KEYPATH_TOTAL_DEPTH * 4 + 4];
    size_t keypath_len = 0;
    if (wally_psbt_get_input_keypath(psbt, i, j, keypath, sizeof(keypath),
                                     &keypath_len) != WALLY_OK)
      continue;
    if (keypath_len < BIP32_KEY_FINGERPRINT_LEN ||
        memcmp(keypath, our_fp, BIP32_KEY_FINGERPRINT_LEN) != 0)
      continue;

    if (!seen_our_fp) {
      seen_our_fp = true;
      size_t copy = keypath_len <= sizeof(result.raw_keypath)
                        ? keypath_len
                        : sizeof(result.raw_keypath);
      memcpy(result.raw_keypath, keypath, copy);
      result.raw_keypath_len = copy;
    }

    /* A. Try whitelist claim */
    claim_t claim = {0};
    if (try_match_whitelist(keypath, keypath_len, is_testnet, &claim)) {
      expected_scripts_t exp = {0};
      if (claim_regenerate(&claim, is_testnet, &exp) &&
          exp.spk_len == utxo_script_len &&
          memcmp(exp.spk, utxo_script, utxo_script_len) == 0) {
        bool ok = true;
        if (exp.redeem_len > 0) {
          unsigned char buf[256];
          size_t psbt_len = 0, written = 0;
          ok = wally_psbt_get_input_redeem_script_len(psbt, i, &psbt_len) ==
                   WALLY_OK &&
               psbt_len == exp.redeem_len &&
               wally_psbt_get_input_redeem_script(psbt, i, buf, sizeof(buf),
                                                  &written) == WALLY_OK &&
               written == exp.redeem_len &&
               memcmp(buf, exp.redeem, exp.redeem_len) == 0;
        }
        if (ok && exp.witness_len > 0) {
          unsigned char buf[256];
          size_t psbt_len = 0, written = 0;
          ok = wally_psbt_get_input_witness_script_len(psbt, i, &psbt_len) ==
                   WALLY_OK &&
               psbt_len == exp.witness_len &&
               wally_psbt_get_input_witness_script(psbt, i, buf, sizeof(buf),
                                                   &written) == WALLY_OK &&
               written == exp.witness_len &&
               memcmp(buf, exp.witness, exp.witness_len) == 0;
        }
        if (ok) {
          result.owned = true;
          result.verified = true;
          result.claim = claim;
          return result;
        }
      }
    }

    /* B. Try registry claims (cursor-paginated) */
    size_t cursor = 0;
    while (true) {
      memset(&claim, 0, sizeof(claim));
      if (!try_match_registry(keypath, keypath_len, &cursor, &claim))
        break;
      expected_scripts_t exp = {0};
      if (!claim_regenerate(&claim, is_testnet, &exp) ||
          exp.spk_len != utxo_script_len ||
          memcmp(exp.spk, utxo_script, utxo_script_len) != 0)
        continue;
      bool ok = true;
      if (exp.redeem_len > 0) {
        unsigned char buf[256];
        size_t psbt_len = 0, written = 0;
        ok = wally_psbt_get_input_redeem_script_len(psbt, i, &psbt_len) ==
                 WALLY_OK &&
             psbt_len == exp.redeem_len &&
             wally_psbt_get_input_redeem_script(psbt, i, buf, sizeof(buf),
                                                &written) == WALLY_OK &&
             written == exp.redeem_len &&
             memcmp(buf, exp.redeem, exp.redeem_len) == 0;
      }
      if (ok && exp.witness_len > 0) {
        unsigned char buf[256];
        size_t psbt_len = 0, written = 0;
        ok = wally_psbt_get_input_witness_script_len(psbt, i, &psbt_len) ==
                 WALLY_OK &&
             psbt_len == exp.witness_len &&
             wally_psbt_get_input_witness_script(psbt, i, buf, sizeof(buf),
                                                 &written) == WALLY_OK &&
             written == exp.witness_len &&
             memcmp(buf, exp.witness, exp.witness_len) == 0;
      }
      if (ok) {
        result.owned = true;
        result.verified = true;
        result.claim = claim;
        return result;
      }
    }
  }

  /* Taproot keypaths — libwally stores PSBT_IN_TAP_BIP32_DERIVATION entries
   * in a separate map whose value has the same `fp(4) | path(4*depth)`
   * shape as the segwit keypaths map. Iterate it and run the same
   * whitelist+registry match. */
  const struct wally_map *tp_paths = &psbt->inputs[i].taproot_leaf_paths;
  for (size_t j = 0; j < tp_paths->num_items; j++) {
    const struct wally_map_item *item = &tp_paths->items[j];
    const unsigned char *val = item->value;
    size_t val_len = item->value_len;
    if (val_len < BIP32_KEY_FINGERPRINT_LEN ||
        memcmp(val, our_fp, BIP32_KEY_FINGERPRINT_LEN) != 0)
      continue;

    if (!seen_our_fp) {
      seen_our_fp = true;
      size_t copy = val_len <= sizeof(result.raw_keypath)
                        ? val_len
                        : sizeof(result.raw_keypath);
      memcpy(result.raw_keypath, val, copy);
      result.raw_keypath_len = copy;
    }

    claim_t claim = {0};
    if (try_match_whitelist(val, val_len, is_testnet, &claim)) {
      expected_scripts_t exp = {0};
      if (claim_regenerate(&claim, is_testnet, &exp) &&
          exp.spk_len == utxo_script_len &&
          memcmp(exp.spk, utxo_script, utxo_script_len) == 0) {
        /* P2TR has no redeem/witness script, so no extra byte-compare needed.
         */
        result.owned = true;
        result.verified = true;
        result.claim = claim;
        return result;
      }
    }

    /* Registry side is unlikely to use taproot keypaths in practice (the
     * registered-descriptor flow builds the standard keypaths map), but
     * paginate anyway for completeness. */
    size_t cursor = 0;
    while (true) {
      memset(&claim, 0, sizeof(claim));
      if (!try_match_registry(val, val_len, &cursor, &claim))
        break;
      expected_scripts_t exp = {0};
      if (claim_regenerate(&claim, is_testnet, &exp) &&
          exp.spk_len == utxo_script_len &&
          memcmp(exp.spk, utxo_script, utxo_script_len) == 0) {
        result.owned = true;
        result.verified = true;
        result.claim = claim;
        return result;
      }
    }
  }

  /* Permissive fallback: fp matched but no verifiable claim */
  if (seen_our_fp && settings_get_permissive_signing()) {
    result.owned = true;
    result.verified = false;
    result.requires_ack = true;
    return result;
  }

  return result;
}

output_ownership_t psbt_classify_output(const struct wally_psbt *psbt, size_t i,
                                        bool is_testnet) {
  output_ownership_t result = {0};

  struct wally_tx *global_tx = NULL;
  if (wally_psbt_get_global_tx_alloc(psbt, &global_tx) != WALLY_OK ||
      !global_tx)
    return result;

  if (i >= global_tx->num_outputs) {
    wally_tx_free(global_tx);
    return result;
  }

  const unsigned char *out_script = global_tx->outputs[i].script;
  size_t out_script_len = global_tx->outputs[i].script_len;

  unsigned char our_fp[BIP32_KEY_FINGERPRINT_LEN];
  if (!key_get_fingerprint(our_fp)) {
    wally_tx_free(global_tx);
    return result;
  }

  size_t keypaths_size = 0;
  wally_psbt_get_output_keypaths_size(psbt, i, &keypaths_size);

  for (size_t j = 0; j < keypaths_size; j++) {
    unsigned char keypath[MAX_KEYPATH_TOTAL_DEPTH * 4 + 4];
    size_t keypath_len = 0;
    if (wally_psbt_get_output_keypath(psbt, i, j, keypath, sizeof(keypath),
                                      &keypath_len) != WALLY_OK)
      continue;
    if (keypath_len < BIP32_KEY_FINGERPRINT_LEN ||
        memcmp(keypath, our_fp, BIP32_KEY_FINGERPRINT_LEN) != 0)
      continue;

    claim_t claim = {0};
    if (try_match_whitelist(keypath, keypath_len, is_testnet, &claim)) {
      expected_scripts_t exp = {0};
      if (claim_regenerate(&claim, is_testnet, &exp) &&
          exp.spk_len == out_script_len &&
          memcmp(exp.spk, out_script, out_script_len) == 0) {
        result.owned = true;
        result.source = claim;
        wally_tx_free(global_tx);
        return result;
      }
    }

    size_t cursor = 0;
    while (true) {
      memset(&claim, 0, sizeof(claim));
      if (!try_match_registry(keypath, keypath_len, &cursor, &claim))
        break;
      expected_scripts_t exp = {0};
      if (claim_regenerate(&claim, is_testnet, &exp) &&
          exp.spk_len == out_script_len &&
          memcmp(exp.spk, out_script, out_script_len) == 0) {
        result.owned = true;
        result.source = claim;
        wally_tx_free(global_tx);
        return result;
      }
    }
  }

  wally_tx_free(global_tx);
  return result;
}

static bool check_keypath_network(const unsigned char *keypath,
                                  size_t keypath_len, bool *is_testnet) {
  if (keypath_len < 12) {
    return false;
  }

  uint32_t coin_type;
  memcpy(&coin_type, keypath + 8, sizeof(uint32_t));
  uint32_t coin_value = coin_type & 0x7FFFFFFF;

  if (coin_value == 0 || coin_value == 1) {
    *is_testnet = (coin_value == 1);
    return true;
  }

  return false;
}

bool psbt_detect_network(const struct wally_psbt *psbt) {
  if (!psbt) {
    return false;
  }

  unsigned char keypath[100];
  size_t keypath_len, keypaths_size;
  bool is_testnet;

  // Check outputs first
  size_t num_outputs = 0;
  wally_psbt_get_num_outputs(psbt, &num_outputs);

  for (size_t i = 0; i < num_outputs; i++) {
    if (wally_psbt_get_output_keypaths_size(psbt, i, &keypaths_size) ==
            WALLY_OK &&
        keypaths_size > 0 &&
        wally_psbt_get_output_keypath(psbt, i, 0, keypath, sizeof(keypath),
                                      &keypath_len) == WALLY_OK &&
        check_keypath_network(keypath, keypath_len, &is_testnet)) {
      return is_testnet;
    }
  }

  // Check inputs as fallback
  size_t num_inputs = 0;
  wally_psbt_get_num_inputs(psbt, &num_inputs);

  for (size_t i = 0; i < num_inputs; i++) {
    if (wally_psbt_get_input_keypaths_size(psbt, i, &keypaths_size) ==
            WALLY_OK &&
        keypaths_size > 0 &&
        wally_psbt_get_input_keypath(psbt, i, 0, keypath, sizeof(keypath),
                                     &keypath_len) == WALLY_OK &&
        check_keypath_network(keypath, keypath_len, &is_testnet)) {
      return is_testnet;
    }
  }

  return false; // Default to mainnet
}

static bool extract_account_from_keypath(const unsigned char *keypath,
                                         size_t keypath_len,
                                         uint32_t *account_out) {
  if (keypath_len < 16) {
    return false;
  }

  uint32_t account;
  memcpy(&account, keypath + 12, sizeof(uint32_t));

  // Remove hardened bit to get actual account number
  *account_out = account & 0x7FFFFFFF;
  return true;
}

int32_t psbt_detect_account(const struct wally_psbt *psbt) {
  if (!psbt) {
    return -1;
  }

  unsigned char keypath[100];
  size_t keypath_len, keypaths_size;
  uint32_t detected_account = 0;
  bool found = false;

  // Check outputs first (more reliable for change outputs)
  size_t num_outputs = 0;
  wally_psbt_get_num_outputs(psbt, &num_outputs);

  for (size_t i = 0; i < num_outputs; i++) {
    if (wally_psbt_get_output_keypaths_size(psbt, i, &keypaths_size) ==
            WALLY_OK &&
        keypaths_size > 0 &&
        wally_psbt_get_output_keypath(psbt, i, 0, keypath, sizeof(keypath),
                                      &keypath_len) == WALLY_OK) {
      uint32_t account;
      if (extract_account_from_keypath(keypath, keypath_len, &account)) {
        if (!found) {
          detected_account = account;
          found = true;
        } else if (account != detected_account) {
          // Inconsistent accounts found
          return -1;
        }
      }
    }
  }

  // Check inputs as fallback
  size_t num_inputs = 0;
  wally_psbt_get_num_inputs(psbt, &num_inputs);

  for (size_t i = 0; i < num_inputs; i++) {
    if (wally_psbt_get_input_keypaths_size(psbt, i, &keypaths_size) ==
            WALLY_OK &&
        keypaths_size > 0 &&
        wally_psbt_get_input_keypath(psbt, i, 0, keypath, sizeof(keypath),
                                     &keypath_len) == WALLY_OK) {
      uint32_t account;
      if (extract_account_from_keypath(keypath, keypath_len, &account)) {
        if (!found) {
          detected_account = account;
          found = true;
        } else if (account != detected_account) {
          // Inconsistent accounts found
          return -1;
        }
      }
    }
  }

  return found ? (int32_t)detected_account : -1;
}

char *psbt_scriptpubkey_to_address(const unsigned char *script,
                                   size_t script_len, bool is_testnet) {
  if (!script || script_len == 0) {
    return NULL;
  }

  size_t script_type = 0;
  if (wally_scriptpubkey_get_type(script, script_len, &script_type) !=
      WALLY_OK) {
    return NULL;
  }

  char *address = NULL;
  const char *hrp = is_testnet ? "tb" : "bc";
  uint32_t network = is_testnet ? WALLY_NETWORK_BITCOIN_TESTNET
                                : WALLY_NETWORK_BITCOIN_MAINNET;

  if (script_type == WALLY_SCRIPT_TYPE_P2WPKH ||
      script_type == WALLY_SCRIPT_TYPE_P2WSH ||
      script_type == WALLY_SCRIPT_TYPE_P2TR) {
    if (wally_addr_segwit_from_bytes(script, script_len, hrp, 0, &address) !=
        WALLY_OK) {
      return NULL;
    }
  } else if (script_type == WALLY_SCRIPT_TYPE_P2PKH ||
             script_type == WALLY_SCRIPT_TYPE_P2SH) {
    if (wally_scriptpubkey_to_address(script, script_len, network, &address) !=
        WALLY_OK) {
      return NULL;
    }
  } else if (script_type == WALLY_SCRIPT_TYPE_OP_RETURN) {
    address = strdup("OP_RETURN");
  }

  return address;
}

bool psbt_get_output_derivation(const struct wally_psbt *psbt,
                                size_t output_index, bool is_testnet,
                                bool *is_change, uint32_t *address_index) {
  if (!psbt || !is_change || !address_index) {
    return false;
  }

  size_t keypaths_size = 0;
  if (wally_psbt_get_output_keypaths_size(psbt, output_index, &keypaths_size) !=
          WALLY_OK ||
      keypaths_size == 0) {
    return false;
  }

  unsigned char our_fingerprint[BIP32_KEY_FINGERPRINT_LEN];
  if (!key_get_fingerprint(our_fingerprint)) {
    return false;
  }

  for (size_t i = 0; i < keypaths_size; i++) {
    unsigned char keypath[100];
    size_t keypath_len = 0;

    if (wally_psbt_get_output_keypath(psbt, output_index, i, keypath,
                                      sizeof(keypath),
                                      &keypath_len) != WALLY_OK ||
        keypath_len < 24) {
      continue;
    }

    if (memcmp(keypath, our_fingerprint, BIP32_KEY_FINGERPRINT_LEN) != 0) {
      continue;
    }

    uint32_t purpose, coin_type, account, change_val, index_val;
    memcpy(&purpose, keypath + 4, sizeof(uint32_t));
    memcpy(&coin_type, keypath + 8, sizeof(uint32_t));
    memcpy(&account, keypath + 12, sizeof(uint32_t));
    memcpy(&change_val, keypath + 16, sizeof(uint32_t));
    memcpy(&index_val, keypath + 20, sizeof(uint32_t));

    uint32_t expected_coin = is_testnet ? (0x80000000 | 1) : 0x80000000;
    uint32_t expected_account = 0x80000000 | wallet_get_account();

    if (purpose == (0x80000000 | 84) && coin_type == expected_coin &&
        account == expected_account && !(change_val & 0x80000000) &&
        !(index_val & 0x80000000)) {
      *is_change = (change_val == 1);
      *address_index = index_val;
      return true;
    }
  }

  return false;
}

static bool claim_network_matches(const claim_t *claim, bool is_testnet) {
  if (!claim)
    return false;

  const uint32_t expected_coin = is_testnet ? 1u : 0u;
  if (claim->kind == CLAIM_WHITELIST)
    return claim->whitelist.coin == expected_coin;

  if (claim->derived_path_len < 2)
    return false;

  return ss_unharden(claim->derived_path[1]) == expected_coin;
}

static bool claim_account_matches_current_wallet(const claim_t *claim) {
  if (!claim)
    return false;

  const uint32_t expected_account = wallet_get_account();
  if (claim->kind == CLAIM_WHITELIST)
    return claim->whitelist.account == expected_account;

  if (claim->derived_path_len < 3)
    return false;

  return ss_unharden(claim->derived_path[2]) == expected_account;
}

bool psbt_inputs_verified_for_signing(const struct wally_psbt *psbt,
                                      bool is_testnet) {
  if (!psbt)
    return false;

  size_t num_inputs = 0;
  if (wally_psbt_get_num_inputs(psbt, &num_inputs) != WALLY_OK ||
      num_inputs == 0) {
    ESP_LOGE(TAG, "PSBT has no signable inputs");
    return false;
  }

  for (size_t i = 0; i < num_inputs; i++) {
    input_ownership_t ownership = psbt_classify_input(psbt, i, is_testnet);
    if (!ownership.owned || !ownership.verified) {
      ESP_LOGE(TAG, "Rejecting PSBT: input %zu is not verified-owned", i);
      return false;
    }

    if (!claim_network_matches(&ownership.claim, is_testnet)) {
      ESP_LOGE(TAG, "Rejecting PSBT: input %zu network mismatch", i);
      return false;
    }

    if (!claim_account_matches_current_wallet(&ownership.claim)) {
      ESP_LOGE(TAG, "Rejecting PSBT: input %zu account mismatch", i);
      return false;
    }
  }

  return true;
}

static bool append_path_component(char *buf, size_t buf_size, size_t *used,
                                  uint32_t component, bool first) {
  if (!buf || !used || *used >= buf_size)
    return false;

  const uint32_t value = ss_unharden(component);
  const bool hardened = ss_is_hardened(component);
  int written = snprintf(buf + *used, buf_size - *used, "%s%u%s",
                         first ? "" : "/", value, hardened ? "'" : "");
  if (written < 0 || (size_t)written >= buf_size - *used)
    return false;

  *used += (size_t)written;
  return true;
}

static bool claim_format_derivation_path_len(const claim_t *claim,
                                             size_t path_len, char *buf,
                                             size_t buf_size) {
  if (!claim || !buf || buf_size < 3 || path_len == 0 ||
      path_len > claim->derived_path_len ||
      claim->derived_path_len > MAX_KEYPATH_TOTAL_DEPTH)
    return false;

  size_t used = 0;
  int written = snprintf(buf, buf_size, "m/");
  if (written < 0 || (size_t)written >= buf_size)
    return false;
  used = (size_t)written;

  for (size_t i = 0; i < path_len; i++) {
    if (!append_path_component(buf, buf_size, &used, claim->derived_path[i],
                               i == 0))
      return false;
  }

  return true;
}

static bool claim_format_derivation_path(const claim_t *claim, char *buf,
                                         size_t buf_size) {
  if (!claim)
    return false;
  return claim_format_derivation_path_len(claim, claim->derived_path_len, buf,
                                          buf_size);
}

static size_t psbt_total_signature_count(const struct wally_psbt *psbt) {
  if (!psbt)
    return 0;

  size_t num_inputs = 0;
  if (wally_psbt_get_num_inputs(psbt, &num_inputs) != WALLY_OK)
    return 0;

  size_t total = 0;
  for (size_t i = 0; i < num_inputs; i++) {
    size_t sigs_size = 0;
    if (wally_psbt_get_input_signatures_size(psbt, i, &sigs_size) == WALLY_OK)
      total += sigs_size;

    size_t tap_sig_len = 0;
    if (wally_psbt_get_input_taproot_signature_len(psbt, i, &tap_sig_len) ==
            WALLY_OK &&
        tap_sig_len > 0)
      total++;

    total += psbt->inputs[i].taproot_leaf_signatures.num_items;
  }

  return total;
}

size_t psbt_sign(struct wally_psbt *psbt, bool is_testnet) {
  if (!psbt || !key_has_signing_key()) {
    ESP_LOGE(TAG, "Invalid PSBT");
    return 0;
  }

  size_t num_inputs = 0;
  if (wally_psbt_get_num_inputs(psbt, &num_inputs) != WALLY_OK) {
    ESP_LOGE(TAG, "Failed to get number of inputs");
    return 0;
  }

  if (!psbt_inputs_verified_for_signing(psbt, is_testnet)) {
    ESP_LOGE(TAG, "PSBT failed ownership verification");
    return 0;
  }

  enum { PSBT_PARENT_KEY_CACHE_SLOTS = 4 };
  typedef struct {
    uint32_t path[MAX_KEYPATH_TOTAL_DEPTH];
    size_t len;
    struct ext_key *key;
    uint32_t last_used;
  } psbt_parent_key_cache_entry_t;

  psbt_parent_key_cache_entry_t parent_cache[PSBT_PARENT_KEY_CACHE_SLOTS] = {0};
  uint32_t cache_use_seq = 0;
  size_t signatures_added = 0;

  for (size_t i = 0; i < num_inputs; i++) {
    input_ownership_t ownership = psbt_classify_input(psbt, i, is_testnet);
    if (!ownership.owned || !ownership.verified) {
      ESP_LOGE(TAG, "Input %zu lost verified-owned status before signing", i);
      continue;
    }

    struct ext_key *derived_key = NULL;
    const size_t full_len = ownership.claim.derived_path_len;
    if (full_len >= 2 && full_len <= MAX_KEYPATH_TOTAL_DEPTH) {
      const size_t parent_len = full_len - 1;
      const uint32_t child_idx = ownership.claim.derived_path[parent_len];
      struct ext_key *parent_key = NULL;

      for (size_t s = 0; s < PSBT_PARENT_KEY_CACHE_SLOTS; s++) {
        if (parent_cache[s].key && parent_cache[s].len == parent_len &&
            memcmp(parent_cache[s].path, ownership.claim.derived_path,
                   parent_len * sizeof(uint32_t)) == 0) {
          parent_key = parent_cache[s].key;
          parent_cache[s].last_used = ++cache_use_seq;
          break;
        }
      }

      if (!parent_key) {
        char parent_path_str[96];
        if (claim_format_derivation_path_len(&ownership.claim, parent_len,
                                             parent_path_str,
                                             sizeof(parent_path_str)) &&
            key_get_derived_key(parent_path_str, &parent_key) && parent_key) {
          size_t target_slot = 0;
          uint32_t oldest_use = UINT32_MAX;
          for (size_t s = 0; s < PSBT_PARENT_KEY_CACHE_SLOTS; s++) {
            if (!parent_cache[s].key) {
              target_slot = s;
              break;
            }
            if (parent_cache[s].last_used < oldest_use) {
              oldest_use = parent_cache[s].last_used;
              target_slot = s;
            }
          }
          if (parent_cache[target_slot].key) {
            bip32_key_free(parent_cache[target_slot].key);
            parent_cache[target_slot].key = NULL;
          }
          memcpy(parent_cache[target_slot].path, ownership.claim.derived_path,
                 parent_len * sizeof(uint32_t));
          parent_cache[target_slot].len = parent_len;
          parent_cache[target_slot].key = parent_key;
          parent_cache[target_slot].last_used = ++cache_use_seq;
        }
      }

      if (parent_key) {
        if (bip32_key_from_parent_alloc(parent_key, child_idx,
                                        BIP32_FLAG_KEY_PRIVATE,
                                        &derived_key) != WALLY_OK) {
          derived_key = NULL;
        }
      }
    }

    if (!derived_key) {
      char path_str[96];
      if (!claim_format_derivation_path(&ownership.claim, path_str,
                                        sizeof(path_str))) {
        ESP_LOGE(TAG, "Failed to format derivation path for input %zu", i);
        continue;
      }

      if (!key_get_derived_key(path_str, &derived_key)) {
        ESP_LOGE(TAG, "Failed to derive key for path: %s", path_str);
        continue;
      }
    }

    size_t before = psbt_total_signature_count(psbt);
    int ret = wally_psbt_sign(psbt, derived_key->priv_key + 1,
                              EC_PRIVATE_KEY_LEN, EC_FLAG_GRIND_R);
    size_t after = psbt_total_signature_count(psbt);

    bip32_key_free(derived_key);

    if (ret == WALLY_OK) {
      if (after > before)
        signatures_added += after - before;
    } else {
      ESP_LOGE(TAG, "Failed to sign input %zu: %d", i, ret);
    }
  }

  for (size_t s = 0; s < PSBT_PARENT_KEY_CACHE_SLOTS; s++) {
    if (parent_cache[s].key) {
      bip32_key_free(parent_cache[s].key);
    }
  }
  memset(parent_cache, 0, sizeof(parent_cache));

  return signatures_added;
}

struct wally_psbt *psbt_trim(const struct wally_psbt *psbt) {
  if (!psbt) {
    return NULL;
  }

  struct wally_tx *global_tx = NULL;
  if (wally_psbt_get_global_tx_alloc(psbt, &global_tx) != WALLY_OK ||
      !global_tx) {
    return NULL;
  }

  struct wally_psbt *trimmed = NULL;
  if (wally_psbt_from_tx(global_tx, 0, 0, &trimmed) != WALLY_OK) {
    wally_tx_free(global_tx);
    return NULL;
  }
  wally_tx_free(global_tx);

  size_t num_inputs = 0;
  wally_psbt_get_num_inputs(psbt, &num_inputs);

  for (size_t i = 0; i < num_inputs; i++) {
    // Copy partial signatures using direct map access
    size_t sigs_size = 0;
    if (wally_psbt_get_input_signatures_size(psbt, i, &sigs_size) == WALLY_OK &&
        sigs_size > 0) {
      // Access the signatures map directly from the source PSBT input
      const struct wally_map *sig_map = &psbt->inputs[i].signatures;
      for (size_t j = 0; j < sig_map->num_items; j++) {
        const struct wally_map_item *item = &sig_map->items[j];
        if (item->key && item->key_len > 0 && item->value &&
            item->value_len > 0) {
          wally_psbt_add_input_signature(trimmed, i, item->key, item->key_len,
                                         item->value, item->value_len);
        }
      }
    }

    // Copy final witness if present
    struct wally_tx_witness_stack *witness = NULL;
    if (wally_psbt_get_input_final_witness_alloc(psbt, i, &witness) ==
            WALLY_OK &&
        witness) {
      wally_psbt_set_input_final_witness(trimmed, i, witness);
      wally_tx_witness_stack_free(witness);
    }

    // Copy final scriptsig if present
    size_t scriptsig_len = 0;
    if (wally_psbt_get_input_final_scriptsig_len(psbt, i, &scriptsig_len) ==
            WALLY_OK &&
        scriptsig_len > 0) {
      unsigned char *scriptsig = malloc(scriptsig_len);
      if (scriptsig) {
        size_t written = 0;
        if (wally_psbt_get_input_final_scriptsig(
                psbt, i, scriptsig, scriptsig_len, &written) == WALLY_OK) {
          wally_psbt_set_input_final_scriptsig(trimmed, i, scriptsig, written);
        }
        free(scriptsig);
      }
    }

    // Copy witness UTXO if present
    struct wally_tx_output *witness_utxo = NULL;
    if (wally_psbt_get_input_witness_utxo_alloc(psbt, i, &witness_utxo) ==
            WALLY_OK &&
        witness_utxo) {
      wally_psbt_set_input_witness_utxo(trimmed, i, witness_utxo);
      wally_tx_output_free(witness_utxo);
    }

    // Copy non-witness UTXO if present (for legacy inputs)
    struct wally_tx *utxo = NULL;
    if (wally_psbt_get_input_utxo_alloc(psbt, i, &utxo) == WALLY_OK && utxo) {
      wally_psbt_set_input_utxo(trimmed, i, utxo);
      wally_tx_free(utxo);
    }

    // Copy redeem script if present (P2SH)
    size_t redeem_len = 0;
    if (wally_psbt_get_input_redeem_script_len(psbt, i, &redeem_len) ==
            WALLY_OK &&
        redeem_len > 0) {
      unsigned char *redeem = malloc(redeem_len);
      if (redeem) {
        size_t written = 0;
        if (wally_psbt_get_input_redeem_script(psbt, i, redeem, redeem_len,
                                               &written) == WALLY_OK) {
          wally_psbt_set_input_redeem_script(trimmed, i, redeem, written);
        }
        free(redeem);
      }
    }

    // Copy witness script if present (P2WSH)
    size_t witness_script_len = 0;
    if (wally_psbt_get_input_witness_script_len(psbt, i, &witness_script_len) ==
            WALLY_OK &&
        witness_script_len > 0) {
      unsigned char *witness_script = malloc(witness_script_len);
      if (witness_script) {
        size_t written = 0;
        if (wally_psbt_get_input_witness_script(psbt, i, witness_script,
                                                witness_script_len,
                                                &written) == WALLY_OK) {
          wally_psbt_set_input_witness_script(trimmed, i, witness_script,
                                              written);
        }
        free(witness_script);
      }
    }

    // Copy taproot key signature if present
    size_t tap_sig_len = 0;
    if (wally_psbt_get_input_taproot_signature_len(psbt, i, &tap_sig_len) ==
            WALLY_OK &&
        tap_sig_len > 0) {
      unsigned char tap_sig[65];
      size_t written = 0;
      if (wally_psbt_get_input_taproot_signature(
              psbt, i, tap_sig, sizeof(tap_sig), &written) == WALLY_OK) {
        wally_psbt_set_input_taproot_signature(trimmed, i, tap_sig, written);
      }
    }
  }

  return trimmed;
}

bool psbt_is_multisig(const struct wally_psbt *psbt) {
  if (!psbt) {
    return false;
  }

  size_t num_inputs = 0;
  if (wally_psbt_get_num_inputs(psbt, &num_inputs) != WALLY_OK ||
      num_inputs == 0) {
    return false;
  }

  // Check first input for multisig indicators
  for (size_t i = 0; i < num_inputs; i++) {
    // Check for witness script (P2WSH - used by native segwit multisig)
    size_t witness_script_len = 0;
    bool has_witness_script = (wally_psbt_get_input_witness_script_len(
                                   psbt, i, &witness_script_len) == WALLY_OK &&
                               witness_script_len > 0);

    // Check for multiple keypaths (indicates multiple signers)
    size_t keypaths_size = 0;
    bool has_multiple_keypaths = (wally_psbt_get_input_keypaths_size(
                                      psbt, i, &keypaths_size) == WALLY_OK &&
                                  keypaths_size > 1);

    // Multisig if has witness script AND multiple keypaths
    if (has_witness_script && has_multiple_keypaths) {
      return true;
    }
  }

  return false;
}

bool psbt_verify_output_with_descriptor(const struct wally_psbt *psbt,
                                        size_t output_index,
                                        const struct wally_tx *global_tx,
                                        bool *is_change,
                                        uint32_t *address_index) {
  if (!psbt || !is_change || !address_index || !wallet_has_descriptor()) {
    return false;
  }

  // Check if output has derivation paths
  size_t keypaths_size = 0;
  if (wally_psbt_get_output_keypaths_size(psbt, output_index, &keypaths_size) !=
          WALLY_OK ||
      keypaths_size == 0) {
    return false; // No derivation info, can't verify
  }

  // Get our fingerprint
  unsigned char our_fingerprint[BIP32_KEY_FINGERPRINT_LEN];
  if (!key_get_fingerprint(our_fingerprint)) {
    return false;
  }

  // Find a keypath that matches our fingerprint and extract derivation info
  uint32_t change_val = 0, index_val = 0;
  bool found_our_key = false;

  for (size_t i = 0; i < keypaths_size; i++) {
    unsigned char keypath[100];
    size_t keypath_len = 0;

    if (wally_psbt_get_output_keypath(psbt, output_index, i, keypath,
                                      sizeof(keypath),
                                      &keypath_len) != WALLY_OK) {
      continue;
    }

    // Check fingerprint match
    if (keypath_len < BIP32_KEY_FINGERPRINT_LEN ||
        memcmp(keypath, our_fingerprint, BIP32_KEY_FINGERPRINT_LEN) != 0) {
      continue;
    }

    // BIP48 multisig path: m/48'/coin'/account'/script'/change/index
    // Keypath: [fingerprint(4)] [purpose(4)] [coin(4)] [account(4)]
    // [script(4)] [change(4)] [index(4)] = 28 bytes
    if (keypath_len >= 28) {
      memcpy(&change_val, keypath + 20, sizeof(uint32_t));
      memcpy(&index_val, keypath + 24, sizeof(uint32_t));
      found_our_key = true;
      break;
    }
  }

  if (!found_our_key) {
    return false; // Our key not in this output's derivation
  }

  // Use provided global_tx or allocate if not provided
  struct wally_tx *allocated_tx = NULL;
  const struct wally_tx *tx = global_tx;
  if (!tx) {
    if (wally_psbt_get_global_tx_alloc(psbt, &allocated_tx) != WALLY_OK ||
        !allocated_tx) {
      return false;
    }
    tx = allocated_tx;
  }

  if (output_index >= tx->num_outputs) {
    if (allocated_tx)
      wally_tx_free(allocated_tx);
    return false;
  }

  const unsigned char *output_script = tx->outputs[output_index].script;
  size_t output_script_len = tx->outputs[output_index].script_len;

  // Generate address at the specific index from descriptor
  char *address = NULL;
  bool success = (change_val == 0)
                     ? wallet_get_multisig_receive_address(index_val, &address)
                     : wallet_get_multisig_change_address(index_val, &address);

  if (!success || !address) {
    if (allocated_tx)
      wally_tx_free(allocated_tx);
    return false;
  }

  // Convert address to scriptPubKey and compare
  unsigned char script[100];
  size_t script_len = 0;
  bool is_testnet = (wallet_get_network() == WALLET_NETWORK_TESTNET);
  const char *hrp = is_testnet ? "tb" : "bc";

  int ret = wally_addr_segwit_to_bytes(address, hrp, 0, script, sizeof(script),
                                       &script_len);
  wally_free_string(address);

  if (ret != WALLY_OK || script_len != output_script_len ||
      memcmp(script, output_script, script_len) != 0) {
    if (allocated_tx)
      wally_tx_free(allocated_tx);
    return false; // Script mismatch - output doesn't match descriptor
  }

  *is_change = (change_val == 1);
  *address_index = index_val;
  if (allocated_tx)
    wally_tx_free(allocated_tx);
  return true;
}
