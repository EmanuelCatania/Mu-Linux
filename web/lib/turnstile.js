'use strict';

const SITEVERIFY_URL = 'https://challenges.cloudflare.com/turnstile/v0/siteverify';
const DEFAULT_TIMEOUT_MS = 5000;

function createTurnstileVerifier(options = {}) {
  const secretKey = typeof options.secretKey === 'string' ? options.secretKey.trim() : '';
  const siteKey = typeof options.siteKey === 'string' ? options.siteKey.trim() : '';
  const required = options.required === true;
  const timeoutMs = Number.isFinite(options.timeoutMs) && options.timeoutMs > 0 ? options.timeoutMs : DEFAULT_TIMEOUT_MS;
  const fetchImpl = options.fetchImpl || global.fetch;
  const logger = options.logger || console;

  return async function verifyTurnstile(token, remoteIp) {
    if (!secretKey) {
      if (required || siteKey) return false;
      return true;
    }
    if (typeof token !== 'string' || !token.trim()) return false;
    if (typeof fetchImpl !== 'function') return false;

    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), timeoutMs);
    try {
      const formData = new URLSearchParams();
      formData.append('secret', secretKey);
      formData.append('response', token);
      if (remoteIp) formData.append('remoteip', String(remoteIp).slice(0, 45));

      const resp = await fetchImpl(SITEVERIFY_URL, {
        method: 'POST',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
        body: formData.toString(),
        signal: controller.signal
      });
      if (!resp || !resp.ok) return false;
      const data = await resp.json();
      return Boolean(data && data.success === true);
    } catch (err) {
      if (logger && typeof logger.warn === 'function') {
        const name = err && err.name ? err.name : 'Error';
        logger.warn(`[turnstile] verification failed: ${name}`);
      }
      return false;
    } finally {
      clearTimeout(timer);
    }
  };
}

module.exports = { createTurnstileVerifier, SITEVERIFY_URL, DEFAULT_TIMEOUT_MS };
