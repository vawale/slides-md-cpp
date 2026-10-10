// Thin presentation shell: C++/WASM produces slide HTML, this file handles
// loading, navigation, scaling and post-processing (highlighting, widgets).
import createSlidesMd from './slides_md.js';

const SLIDE_WIDTH = 1280;
const SLIDE_HEIGHT = 720;

const deckEl = document.getElementById('deck');
const progressEl = document.getElementById('progress');

// Registry for interactive slide elements (e.g. point clouds), keyed by
// data-kind. Each entry: { mount(canvas), unmount(canvas) }.
export const widgets = {};

let slides = [];
let current = 0;

function toArray(vector) {
  const out = [];
  for (let i = 0; i < vector.size(); ++i) out.push(vector.get(i));
  vector.delete();
  return out;
}

// Resolves relative image/link URLs against the deck's location, so a deck
// can live in a subdirectory next to its images. Links open in a new tab.
function resolveUrls(root, deckUrl) {
  for (const img of root.querySelectorAll('img[src]')) {
    img.setAttribute('src', new URL(img.getAttribute('src'), deckUrl).href);
  }
  for (const a of root.querySelectorAll('a[href]')) {
    const href = a.getAttribute('href');
    if (href.startsWith('#')) continue;
    a.setAttribute('href', new URL(href, deckUrl).href);
    a.target = '_blank';
    a.rel = 'noopener noreferrer';
  }
}

function forEachWidget(slide, action) {
  for (const el of slide.querySelectorAll('.widget[data-kind]')) {
    widgets[el.dataset.kind]?.[action]?.(el);
  }
}

function show(index) {
  if (slides.length === 0) return;
  const next = Math.max(0, Math.min(index, slides.length - 1));
  if (slides[current]) forEachWidget(slides[current], 'unmount');
  slides.forEach((s, i) => {
    s.classList.toggle('past', i < next);
    s.classList.toggle('present', i === next);
    s.classList.toggle('future', i > next);
  });
  current = next;
  forEachWidget(slides[current], 'mount');
  progressEl.style.width = `${((current + 1) / slides.length) * 100}%`;
  history.replaceState(null, '', `#/${current + 1}`);
}

function indexFromHash() {
  const n = Number.parseInt(location.hash.replace('#/', ''), 10);
  return Number.isNaN(n) ? 0 : n - 1;
}

function scale() {
  const factor = Math.min(innerWidth / SLIDE_WIDTH, innerHeight / SLIDE_HEIGHT);
  deckEl.style.transform = `translate(-50%, -50%) scale(${factor})`;
}

function onKey(event) {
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
}

async function main() {
  const params = new URLSearchParams(location.search);
  const deckUrl = new URL(params.get('deck') ?? 'demo.md', location.href);

  const [module, markdown] = await Promise.all([
    createSlidesMd(),
    fetch(deckUrl).then((r) => {
      if (!r.ok) throw new Error(`failed to load ${deckUrl}: ${r.status}`);
      return r.text();
    }),
  ]);

  const htmlSlides = toArray(module.renderDeck(markdown));
  // Build in an inert <template> so images don't start loading before their
  // URLs are resolved.
  const template = document.createElement('template');
  template.innerHTML = htmlSlides.map((h) => `<section class="slide">${h}</section>`).join('');
  resolveUrls(template.content, deckUrl);
  deckEl.replaceChildren(template.content);
  slides = [...deckEl.querySelectorAll('.slide')];

  globalThis.hljs?.highlightAll();

  scale();
  addEventListener('resize', scale);
  addEventListener('keydown', onKey);
  addEventListener('hashchange', () => show(indexFromHash()));
  show(indexFromHash());
}

main().catch((err) => {
  deckEl.innerHTML = `<section class="slide present"><pre class="error"></pre></section>`;
  deckEl.querySelector('.error').textContent = String(err);
  console.error(err);
});
