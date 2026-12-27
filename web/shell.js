// WASM viewer: fetches a markdown deck from the same site (?deck=path.md), renders it with the
// C++ core compiled to WebAssembly, then hands over to presenter.js.
import createSlidesMd from './slides_md.js';

const slidesMd = globalThis.slidesMd;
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
  // The viewer may be hosted publicly: don't let a link make it present someone
  // else's deck under this site's name. mode: 'same-origin' covers redirects.
  if (deckUrl.origin !== location.origin) {
    throw new Error(`decks must be on the same site as the viewer: ${deckUrl}`);
  }

  const [module, markdown] = await Promise.all([
    createSlidesMd(),
    // Decks change all the time: always revalidate rather than let the browser
    // reuse a heuristically cached copy (simple servers send no cache headers).
    fetch(deckUrl, { cache: 'no-cache', mode: 'same-origin' }).then((r) => {
      if (!r.ok) throw new Error(`failed to load ${deckUrl}: ${r.status}`);
      return r.text();
    }),
  ]);

  // Raw .ply files are parsed, downsampled and packed by the C++ core.
  slidesMd.pointCloudLoader = (bytes, maxPoints) => {
    const result = module.packPointCloud(bytes, maxPoints ?? module.defaultMaxPoints);
    if (result.error) throw new Error(result.error);
    return result.data.buffer;
  };

  // ?renderer=threejs|webgl2 picks the point cloud renderer for the whole deck.
  slidesMd.defaultRenderer = params.get('renderer') ?? slidesMd.defaultRenderer;
  slidesMd.loadWebgl2Module = () => import('./slides_md_webgl2.js').then((m) => m.default());

  const htmlSlides = toArray(module.renderDeck(markdown));
  // Build in an inert <template> so images don't start loading before their
  // URLs are resolved.
  const template = document.createElement('template');
  template.innerHTML = htmlSlides.map((h) => `<section class="slide">${h}</section>`).join('');
  slidesMd.resolveUrls(template.content, deckUrl);
  deckEl.replaceChildren(template.content);
  slidesMd.present();
}

main().catch((err) => {
  deckEl.innerHTML = `<section class="slide present"><pre class="error"></pre></section>`;
  deckEl.querySelector('.error').textContent = String(err);
  console.error(err);
});
