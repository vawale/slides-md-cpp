// WASM viewer: fetches a markdown deck (?deck=path.md), renders it with the
// C++ core compiled to WebAssembly, then hands over to presenter.js.
import createSlidesMd from './slides_md.js';

const { resolveUrls, present } = globalThis.slidesMd;
const deckEl = document.getElementById('deck');

function toArray(vector) {
  const out = [];
  for (let i = 0; i < vector.size(); ++i) out.push(vector.get(i));
  vector.delete();
  return out;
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
  present();
}

main().catch((err) => {
  deckEl.innerHTML = `<section class="slide present"><pre class="error"></pre></section>`;
  deckEl.querySelector('.error').textContent = String(err);
  console.error(err);
});
