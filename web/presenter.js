// Presentation runtime shared by the WASM viewer (index.html + shell.js) and
// the HTML files produced by the slides-md CLI, where it is inlined.
// Classic script (not a module) so it can be embedded in a plain <script>.
// Expects #deck containing <section class="slide"> elements and #progress.
(() => {
  const SLIDE_WIDTH = 1280;
  const SLIDE_HEIGHT = 720;

  // Registry for interactive slide elements, keyed by data-kind. Each entry:
  // { mount(element), unmount(element) }, called when its slide is shown/left.
  const widgets = {};

  // Optional converter from a raw PLY file to the packed point cloud format,
  // installed by the WASM viewer (shell.js). CLI output embeds packed data, so
  // it does not need one.
  //   (bytes: Uint8Array, maxPoints?: number) => ArrayBuffer
  //
  // Point clouds are drawn by one of several renderers (see `pointCloudRenderers`
  // below), chosen per slide with a `renderer=` attribute, else `defaultRenderer`.
  // `loadWebgl2Module` returns a promise of the C++ WebGL2 renderer's
  // Emscripten module; pages that ship it install the loader.
  const api = {
    widgets,
    resolveUrls,
    present,
    pointCloudLoader: null,
    pointCloudRenderers: {},
    defaultRenderer: 'threejs',
    loadWebgl2Module: null,
  };

  // Resolves relative image/link URLs against `baseUrl`, so a deck can live
  // in a subdirectory next to its images. Links open in a new tab.
  function resolveUrls(root, baseUrl) {
    for (const img of root.querySelectorAll('img[src]')) {
      img.setAttribute('src', new URL(img.getAttribute('src'), baseUrl).href);
    }
    for (const el of root.querySelectorAll('[data-src]')) {
      el.dataset.src = new URL(el.dataset.src, baseUrl).href;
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

  // ---- Point clouds: loading ------------------------------------------------

  // Decodes the packed format written by slides_md::pack() (point_cloud.hpp).
  // Returns null if the buffer is not packed (e.g. a raw PLY file).
  function decodePackedCloud(buffer) {
    const HEADER_SIZE = 40;
    if (buffer.byteLength < HEADER_SIZE) return null;
    const view = new DataView(buffer);
    const magic = String.fromCharCode(...new Uint8Array(buffer, 0, 4));
    if (magic !== 'SMPC') return null;
    if (view.getUint32(4, true) !== 1) throw new Error('unsupported point cloud version');
    const count = view.getUint32(8, true);
    const hasColors = (view.getUint32(12, true) & 1) !== 0;
    const min = [0, 1, 2].map((i) => view.getFloat32(16 + 4 * i, true));
    const max = [0, 1, 2].map((i) => view.getFloat32(28 + 4 * i, true));
    // Typed arrays use the platform byte order; every browser platform is little-endian.
    const positions = new Uint16Array(buffer, HEADER_SIZE, count * 3);
    const colors = hasColors ? new Uint8Array(buffer, HEADER_SIZE + count * 6, count * 3) : null;
    return { count, min, max, positions, colors, bytes: new Uint8Array(buffer) };
  }

  async function fetchPointCloud(el) {
    const src = el.dataset.src;
    if (!src) throw new Error('pointcloud needs a src attribute');
    const response = await fetch(src);
    if (!response.ok) throw new Error(`cannot load ${src}: ${response.status}`);
    const buffer = await response.arrayBuffer();
    const packed = decodePackedCloud(buffer);
    if (packed) return packed;
    if (!api.pointCloudLoader) throw new Error(`${src} was not embedded; rebuild the deck with slides-md`);
    const maxPoints = Number.parseInt(el.dataset.maxPoints ?? '', 10);
    return decodePackedCloud(api.pointCloudLoader(new Uint8Array(buffer), Number.isNaN(maxPoints) ? undefined : maxPoints));
  }

  // ---- Point clouds (three.js) ----------------------------------------------

  // three.js is loaded on first use, through the page's import map, so decks
  // without point clouds never download it.
  let threePromise = null;
  function loadThree() {
    threePromise ??= Promise.all([import('three'), import('three/addons/controls/OrbitControls.js')]).then(
      ([THREE, controls]) => ({ THREE, OrbitControls: controls.OrbitControls }));
    return threePromise;
  }

  // Builds a three.js scene for one widget; returns { dispose }.
  function createThreeView({ THREE, OrbitControls }, el, cloud) {
    const background = el.dataset.background;
    const renderer = new THREE.WebGLRenderer({ antialias: true, alpha: !background });
    renderer.setPixelRatio(devicePixelRatio);
    // PLY colors are already sRGB bytes and nothing is lit, so pass them to the
    // screen unchanged instead of treating them as linear and re-encoding.
    renderer.outputColorSpace = THREE.LinearSRGBColorSpace;
    el.append(renderer.domElement);

    const scene = new THREE.Scene();
    if (background) scene.background = new THREE.Color(background);

    // Positions are uint16 normalized to the bounding box: the GPU sees [0, 1],
    // and the object's scale and position map that back to real coordinates.
    const geometry = new THREE.BufferGeometry();
    geometry.setAttribute('position', new THREE.Uint16BufferAttribute(cloud.positions, 3, true));
    if (cloud.colors) geometry.setAttribute('color', new THREE.Uint8BufferAttribute(cloud.colors, 3, true));
    const material = new THREE.PointsMaterial({
      size: Number.parseFloat(el.dataset.pointSize ?? '2'),
      sizeAttenuation: false,
      vertexColors: Boolean(cloud.colors),
      color: cloud.colors ? 0xffffff : 0x42affa,
    });
    const points = new THREE.Points(geometry, material);
    const size = cloud.max.map((value, i) => value - cloud.min[i]);
    points.scale.set(...size.map((s) => s || 1));
    points.position.set(...cloud.min);
    points.frustumCulled = false; // the bounding sphere is computed in normalized space
    scene.add(points);

    // Frame the whole cloud. up=-y suits camera-frame data (e.g. Zivid: y down,
    // z forward), viewed from the sensor's side.
    const center = new THREE.Vector3(...cloud.min.map((value, i) => value + size[i] / 2));
    const radius = Math.max(Math.hypot(...size) / 2, 1e-6);
    const fov = 45;
    const camera = new THREE.PerspectiveCamera(fov, 1, radius / 100, radius * 100);
    const cameraFrame = el.dataset.up === '-y';
    camera.up.set(0, cameraFrame ? -1 : 1, 0);
    // Fit the box's x/y extent into the view at the widget's aspect ratio, from
    // in front of its nearest z face, with a small margin.
    const tanHalfFov = Math.tan(THREE.MathUtils.degToRad(fov / 2));
    const aspect = el.clientWidth / Math.max(el.clientHeight, 1) || 1;
    const fitDistance = Math.max(size[1] / 2 / tanHalfFov, size[0] / 2 / (tanHalfFov * aspect));
    const distance = 1.1 * fitDistance + size[2] / 2;
    camera.position.copy(center).add(new THREE.Vector3(0, 0, cameraFrame ? -distance : distance));

    const controls = new OrbitControls(camera, renderer.domElement);
    controls.target.copy(center);
    controls.enableDamping = true;
    controls.autoRotate = 'autoRotate' in el.dataset;
    controls.update();

    const resize = () => {
      const width = el.clientWidth;
      const height = el.clientHeight;
      if (width === 0 || height === 0) return;
      renderer.setSize(width, height, false);
      camera.aspect = width / height;
      camera.updateProjectionMatrix();
    };
    const observer = new ResizeObserver(resize);
    observer.observe(el);
    resize();
    renderer.setAnimationLoop(() => {
      controls.update();
      renderer.render(scene, camera);
    });

    return {
      dispose() {
        renderer.setAnimationLoop(null);
        observer.disconnect();
        controls.dispose();
        geometry.dispose();
        material.dispose();
        renderer.dispose();
        renderer.forceContextLoss(); // browsers allow only a few live WebGL contexts
        renderer.domElement.remove();
      },
    };
  }

  // ---- Point clouds (C++ WebGL2, src/render/webgl2) -------------------------

  let webgl2Promise = null;
  function loadWebgl2() {
    if (!api.loadWebgl2Module) {
      return Promise.reject(new Error('the webgl2 renderer is not included in this page'));
    }
    webgl2Promise ??= api.loadWebgl2Module();
    return webgl2Promise;
  }

  // The C++ view finds its canvas by CSS selector, so each one gets an id.
  let canvasCount = 0;
  function createWebgl2View(module, el, cloud) {
    const canvas = document.createElement('canvas');
    canvas.id = `slides-md-pointcloud-${++canvasCount}`;
    el.append(canvas);
    const view = new module.PointCloudView(`#${canvas.id}`, cloud.bytes, {
      pointSize: Number.parseFloat(el.dataset.pointSize ?? '2'),
      upIsNegativeY: el.dataset.up === '-y',
      autoRotate: 'autoRotate' in el.dataset,
      background: el.dataset.background ?? '',
    });
    const dispose = () => {
      view.delete(); // stops its frame loop and frees its GL objects
      canvas.getContext('webgl2')?.getExtension('WEBGL_lose_context')?.loseContext();
      canvas.remove();
    };
    const error = view.error();
    if (error) {
      dispose();
      throw new Error(error);
    }
    return { dispose };
  }

  // Each renderer: load() resolves to whatever create(loaded, el, cloud) needs.
  Object.assign(api.pointCloudRenderers, {
    threejs: { load: loadThree, create: createThreeView },
    webgl2: { load: loadWebgl2, create: createWebgl2View },
  });

  const setStatus = (el, status, message = '') => {
    el.dataset.status = status;
    el.dataset.message = message;
  };

  widgets.pointcloud = {
    async mount(el) {
      const token = {};
      el.mountToken = token;
      if (el.dataset.height) el.style.height = `${Number.parseFloat(el.dataset.height)}px`;
      setStatus(el, 'loading', 'Loading point cloud…');
      try {
        const name = el.dataset.renderer ?? api.defaultRenderer;
        const renderer = api.pointCloudRenderers[name];
        if (!renderer) {
          throw new Error(`unknown renderer "${name}" (available: ${Object.keys(api.pointCloudRenderers).join(', ')})`);
        }
        el.cloudPromise ??= fetchPointCloud(el); // cached across visits to the slide
        const [loaded, cloud] = await Promise.all([renderer.load(), el.cloudPromise]);
        if (el.mountToken !== token) return; // the slide was left while loading
        el.view = renderer.create(loaded, el, cloud);
        setStatus(el, 'ready');
      } catch (error) {
        el.cloudPromise = null;
        setStatus(el, 'error', error.message ?? String(error));
        console.error(error);
      }
    },
    unmount(el) {
      el.mountToken = null;
      el.view?.dispose();
      el.view = null;
    },
  };

  globalThis.slidesMd = api;
})();
