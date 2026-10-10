// Presentation runtime shared by the WASM viewer (index.html + shell.js) and
// the HTML files produced by the slides-md CLI, where it is inlined.
// Classic script (not a module) so it can be embedded in a plain <script>.
// Expects #deck containing <section class="slide"> elements and #progress.
(() => {
  const SLIDE_WIDTH = 1280;
  const SLIDE_HEIGHT = 720;

  // Registry for interactive slide elements (e.g. point clouds), keyed by
  // data-kind. Each entry: { mount(canvas), unmount(canvas) }.
  const widgets = {};

  // Resolves relative image/link URLs against `baseUrl`, so a deck can live
  // in a subdirectory next to its images. Links open in a new tab.
  function resolveUrls(root, baseUrl) {
    for (const img of root.querySelectorAll('img[src]')) {
      img.setAttribute('src', new URL(img.getAttribute('src'), baseUrl).href);
    }
    for (const a of root.querySelectorAll('a[href]')) {
      const href = a.getAttribute('href');
      if (href.startsWith('#')) continue;
      a.setAttribute('href', new URL(href, baseUrl).href);
      a.target = '_blank';
      a.rel = 'noopener noreferrer';
    }
  }

  function present() {
    const deckEl = document.getElementById('deck');
    const progressEl = document.getElementById('progress');
    const slides = [...deckEl.querySelectorAll('.slide')];
    let current = 0;

    const forEachWidget = (slide, action) => {
      for (const el of slide.querySelectorAll('.widget[data-kind]')) {
        widgets[el.dataset.kind]?.[action]?.(el);
      }
    };

    const show = (index) => {
      if (slides.length === 0) return;
      const next = Math.max(0, Math.min(index, slides.length - 1));
      forEachWidget(slides[current], 'unmount');
      slides.forEach((s, i) => {
        s.classList.toggle('past', i < next);
        s.classList.toggle('present', i === next);
        s.classList.toggle('future', i > next);
      });
      current = next;
      forEachWidget(slides[current], 'mount');
      progressEl.style.width = `${((current + 1) / slides.length) * 100}%`;
      history.replaceState(null, '', `#/${current + 1}`);
    };

    const indexFromHash = () => {
      const n = Number.parseInt(location.hash.replace('#/', ''), 10);
      return Number.isNaN(n) ? 0 : n - 1;
    };

    const scale = () => {
      const factor = Math.min(innerWidth / SLIDE_WIDTH, innerHeight / SLIDE_HEIGHT);
      deckEl.style.transform = `translate(-50%, -50%) scale(${factor})`;
    };

    const onKey = (event) => {
      switch (event.key) {
        case 'ArrowRight': case 'ArrowDown': case 'PageDown': case ' ': case 'l': case 'j':
          show(current + 1); break;
        case 'ArrowLeft': case 'ArrowUp': case 'PageUp': case 'h': case 'k':
          show(current - 1); break;
        case 'Home': show(0); break;
        case 'End': show(slides.length - 1); break;
        default: return;
      }
      event.preventDefault();
    };

    globalThis.hljs?.highlightAll();
    scale();
    addEventListener('resize', scale);
    addEventListener('keydown', onKey);
    addEventListener('hashchange', () => show(indexFromHash()));
    show(indexFromHash());
  }

  globalThis.slidesMd = { widgets, resolveUrls, present };
})();
