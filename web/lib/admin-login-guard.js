'use strict';

const MAX_FAILURES = 5;
const WINDOW_MS = 15 * 60 * 1000;
const LOCKOUT_MS = 15 * 60 * 1000;
const MAX_ENTRIES = 5000;

function createAdminLoginGuard(options = {}) {
  const maxFailures = Number.isInteger(options.maxFailures) && options.maxFailures > 0 ? options.maxFailures : MAX_FAILURES;
  const windowMs = Number.isFinite(options.windowMs) && options.windowMs > 0 ? options.windowMs : WINDOW_MS;
  const lockoutMs = Number.isFinite(options.lockoutMs) && options.lockoutMs > 0 ? options.lockoutMs : LOCKOUT_MS;
  const maxEntries = Number.isInteger(options.maxEntries) && options.maxEntries > 0 ? options.maxEntries : MAX_ENTRIES;
  const now = typeof options.now === 'function' ? options.now : Date.now;
  const entries = new Map();

  function key(username) {
    return String(username ?? '').trim().toLowerCase().slice(0, 128);
  }

  function prune(nowMs) {
    for (const [entryKey, entry] of entries) {
      if (entry.expiresAt <= nowMs && entry.lockedUntil <= nowMs) entries.delete(entryKey);
    }
  }

  function isLocked(username) {
    const entryKey = key(username);
    if (!entryKey) return 0;
    const entry = entries.get(entryKey);
    if (!entry) return 0;
    const nowMs = now();
    if (entry.lockedUntil > nowMs) return entry.lockedUntil - nowMs;
    if (entry.expiresAt <= nowMs) entries.delete(entryKey);
    return 0;
  }

  function recordFailure(username) {
    const entryKey = key(username);
    if (!entryKey) return { locked: false, retryAfterMs: 0 };
    const nowMs = now();
    let entry = entries.get(entryKey);
    if (!entry || (entry.expiresAt <= nowMs && entry.lockedUntil <= nowMs)) {
      if (entries.size >= maxEntries) prune(nowMs);
      if (entries.size >= maxEntries) entries.delete(entries.keys().next().value);
      entry = { failures: 0, expiresAt: nowMs + windowMs, lockedUntil: 0 };
    }
    entry.failures += 1;
    if (entry.failures >= maxFailures) {
      entry.lockedUntil = nowMs + lockoutMs;
      entry.expiresAt = entry.lockedUntil;
    }
    entries.set(entryKey, entry);
    const retryAfterMs = Math.max(0, entry.lockedUntil - nowMs);
    return { locked: retryAfterMs > 0, retryAfterMs };
  }

  function reset(username) {
    const entryKey = key(username);
    if (entryKey) entries.delete(entryKey);
  }

  return { isLocked, recordFailure, reset, size: () => entries.size };
}

module.exports = { createAdminLoginGuard, MAX_FAILURES, WINDOW_MS, LOCKOUT_MS, MAX_ENTRIES };
