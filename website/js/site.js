/* PrismView showcase: progressive enhancement only. The page works without this file. */
(function () {
  'use strict';

  var root = document.documentElement;
  root.classList.add('js-reveal');

  /* Storage wrapped in try/catch: private mode or disabled storage must not break the page. */
  function readTheme() {
    try { return localStorage.getItem('prismview-theme'); } catch (e) { return null; }
  }
  function saveTheme(value) {
    try { localStorage.setItem('prismview-theme', value); } catch (e) { /* ignore */ }
  }

  var toastRegion = document.querySelector('.toast-region');
  function toast(message) {
    if (!toastRegion) return;
    var el = document.createElement('div');
    el.className = 'toast';
    el.setAttribute('role', 'status');
    el.textContent = message;
    toastRegion.appendChild(el);
    requestAnimationFrame(function () { el.classList.add('is-visible'); });
    setTimeout(function () {
      el.classList.remove('is-visible');
      setTimeout(function () { el.remove(); }, 250);
    }, 2800);
  }

  /* Theme toggle */
  var themeButton = document.querySelector('[data-theme-toggle]');
  function applyTheme(theme) {
    root.setAttribute('data-theme', theme);
    if (themeButton) {
      themeButton.setAttribute('aria-label', theme === 'light' ? 'Switch to dark theme' : 'Switch to light theme');
      themeButton.setAttribute('title', theme === 'light' ? 'Switch to dark theme' : 'Switch to light theme');
    }
  }
  applyTheme(readTheme() === 'light' ? 'light' : 'dark');
  if (themeButton) {
    themeButton.addEventListener('click', function () {
      var next = root.getAttribute('data-theme') === 'light' ? 'dark' : 'light';
      applyTheme(next);
      saveTheme(next);
      toast(next === 'light' ? 'Light theme on' : 'Dark theme on');
    });
  }

  /* Mobile navigation drawer */
  var menuButton = document.querySelector('[data-menu-toggle]');
  var nav = document.getElementById('site-nav');
  function setMenu(open) {
    if (!menuButton || !nav) return;
    nav.classList.toggle('is-open', open);
    menuButton.setAttribute('aria-expanded', String(open));
    menuButton.setAttribute('aria-label', open ? 'Close menu' : 'Open menu');
  }
  if (menuButton && nav) {
    menuButton.addEventListener('click', function () {
      setMenu(!nav.classList.contains('is-open'));
    });
    nav.addEventListener('click', function (e) {
      if (e.target.closest('a')) setMenu(false);
    });
    document.addEventListener('keydown', function (e) {
      if (e.key === 'Escape' && nav.classList.contains('is-open')) {
        setMenu(false);
        menuButton.focus();
      }
    });
  }

  /* Disabled download control: explain, do not navigate */
  document.querySelectorAll('[aria-disabled="true"]').forEach(function (el) {
    el.addEventListener('click', function (e) {
      e.preventDefault();
      toast('No download is published yet.');
    });
  });

  /* Scroll reveal */
  var reduce = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  var targets = document.querySelectorAll('.section, .hero .hero-copy, .hero .preview-frame, .card');
  targets.forEach(function (el) { el.classList.add('reveal'); });
  if (reduce || !('IntersectionObserver' in window)) {
    targets.forEach(function (el) { el.classList.add('is-visible'); });
  } else {
    var io = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        if (entry.isIntersecting) {
          entry.target.classList.add('is-visible');
          io.unobserve(entry.target);
        }
      });
    }, { rootMargin: '0px 0px -8% 0px', threshold: 0.08 });
    targets.forEach(function (el) { io.observe(el); });
  }
})();
