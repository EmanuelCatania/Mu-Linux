(function () {
  function reset(form) {
    delete form.dataset.submitting;
    form.removeAttribute('aria-busy');
    form.querySelectorAll('.is-submitting').forEach((button) => {
      button.classList.remove('is-submitting');
      button.removeAttribute('aria-disabled');
    });
  }

  document.addEventListener('submit', (event) => {
    const form = event.target;
    if (!(form instanceof HTMLFormElement) || event.defaultPrevented) return;
    if (form.dataset.submitting === '1') {
      event.preventDefault();
      return;
    }
    form.dataset.submitting = '1';
    form.setAttribute('aria-busy', 'true');
    form.querySelectorAll('button[type="submit"], button:not([type]), input[type="submit"]').forEach((button) => {
      button.classList.add('is-submitting');
      button.setAttribute('aria-disabled', 'true');
    });
  });

  window.addEventListener('pageshow', () => {
    document.querySelectorAll('form[data-submitting]').forEach(reset);
  });
})();
