(function () {
  function labelFor(button, showing) {
    const text = showing
      ? button.dataset.hideLabel || 'Ocultar'
      : button.dataset.showLabel || 'Mostrar';
    const aria = showing
      ? button.dataset.hideAria || text
      : button.dataset.showAria || text;
    return { text, aria };
  }

  function showToggles() {
    document.querySelectorAll('[data-password-toggle]').forEach((button) => {
      button.hidden = false;
    });
  }

  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', showToggles);
  else showToggles();

  document.addEventListener('click', (event) => {
    const button = event.target.closest('[data-password-toggle]');
    if (!button) return;
    const input = document.getElementById(button.getAttribute('data-password-toggle') || '');
    if (!input) return;
    const show = input.type === 'password';
    input.type = show ? 'text' : 'password';
    button.setAttribute('aria-pressed', String(show));
    const label = labelFor(button, show);
    button.textContent = label.text;
    button.setAttribute('aria-label', label.aria);
    input.focus({ preventScroll: true });
  });
})();
