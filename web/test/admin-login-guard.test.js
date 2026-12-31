const test = require('node:test');
const assert = require('node:assert/strict');
const { createAdminLoginGuard, MAX_FAILURES, WINDOW_MS, LOCKOUT_MS } = require('../lib/admin-login-guard');

test('el guard bloquea por usuario tras 5 fallos y se reinicia al vencer la espera', () => {
  let now = 1_000_000;
  const guard = createAdminLoginGuard({ now: () => now });
  for (let i = 0; i < MAX_FAILURES - 1; i += 1) {
    assert.equal(guard.recordFailure(' Admin ').locked, false);
    assert.equal(guard.isLocked('admin'), 0);
  }
  const last = guard.recordFailure('ADMIN');
  assert.equal(last.locked, true);
  assert.equal(last.retryAfterMs, LOCKOUT_MS);
  assert.equal(guard.isLocked('admin'), LOCKOUT_MS);
  now += LOCKOUT_MS - 1;
  assert.equal(guard.isLocked('admin'), 1);
  now += 1;
  assert.equal(guard.isLocked('admin'), 0);
  assert.equal(guard.size(), 0);
  assert.equal(WINDOW_MS, 15 * 60 * 1000);
});

test('reset limpia fallos y el guard no crece sin límite', () => {
  let now = 0;
  const guard = createAdminLoginGuard({ now: () => now, maxEntries: 3, maxFailures: 2, windowMs: 100, lockoutMs: 500 });
  guard.recordFailure('one');
  guard.recordFailure('two');
  guard.recordFailure('three');
  guard.recordFailure('four');
  assert.equal(guard.size(), 3);
  guard.recordFailure('one');
  assert.equal(guard.isLocked('one'), 0);
  assert.equal(guard.isLocked('two'), 0);
  guard.reset('one');
  assert.equal(guard.isLocked('one'), 0);
  assert.equal(guard.isLocked(''), 0);
  assert.equal(guard.recordFailure('').locked, false);
});
