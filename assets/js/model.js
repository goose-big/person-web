/* 项目三维模型查看器：零配置，挂到 [data-model] 上即可。
   依赖 three.min.js / GLTFLoader.js / OrbitControls.js（均为本地文件）。 */
(function () {
  var nodes = [].slice.call(document.querySelectorAll('[data-model]'));
  if (!nodes.length || !window.THREE) return;

  nodes.forEach(function (el) { boot(el); });

  function boot(el) {
    var src = el.getAttribute('data-model');
    var started = false;
    var io = new IntersectionObserver(function (es) {
      es.forEach(function (e) {
        if (e.isIntersecting) { io.disconnect(); start(); }
      });
    }, { rootMargin: '300px' });
    io.observe(el);

    function start() {
      if (started) return;
      started = true;
      var holder = el.querySelector('.viewer__stage');
      if (!holder) return;

      var renderer;
      try {
        renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true });
      } catch (e) {
        el.classList.add('is-fail');
        return;
      }
      renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
      renderer.outputEncoding = THREE.sRGBEncoding;
      var canvas = renderer.domElement;
      holder.appendChild(canvas);

      var scene = new THREE.Scene();
      var camera = new THREE.PerspectiveCamera(32, 1, 1, 4000);
      camera.position.set(190, 150, 250);

      scene.add(new THREE.HemisphereLight(0xffffff, 0xccd5e0, 0.22));
      var key = new THREE.DirectionalLight(0xffffff, 0.46);
      key.position.set(220, 320, 260);
      scene.add(key);
      var fill = new THREE.DirectionalLight(0xdfe7f2, 0.14);
      fill.position.set(-260, 120, -200);
      scene.add(fill);
      var rim = new THREE.DirectionalLight(0xbcd0ff, 0.08);
      rim.position.set(0, -180, 220);
      scene.add(rim);

      var controls = new THREE.OrbitControls(camera, canvas);
      controls.enableDamping = true;
      controls.dampingFactor = 0.075;
      controls.rotateSpeed = 0.85;
      controls.zoomSpeed = 0.8;
      controls.enablePan = false;
      controls.autoRotate = true;
      controls.autoRotateSpeed = 0.9;
      controls.minDistance = 60;
      controls.maxDistance = 1200;

      var pauseTimer = 0;
      controls.addEventListener('start', function () {
        controls.autoRotate = false;
        clearTimeout(pauseTimer);
      });
      controls.addEventListener('end', function () {
        clearTimeout(pauseTimer);
        pauseTimer = setTimeout(function () { controls.autoRotate = true; }, 2600);
      });

      var model = null;
      var modelSize = 1;
      var modelRadius = 1;

      function fitCamera() {
        if (!model) return;
        var vFov = camera.fov * Math.PI / 180;
        var hFov = 2 * Math.atan(Math.tan(vFov / 2) * (camera.aspect || 1.6));
        var d = Math.max(modelRadius / Math.sin(vFov / 2), modelRadius / Math.sin(hFov / 2)) * 1.12;
        camera.position.copy(new THREE.Vector3(0.55, 0.42, 0.86).normalize().multiplyScalar(d));
        controls.target.set(0, 0, 0);
        controls.update();
      }
      var loader = new THREE.GLTFLoader();
      loader.load(src, function (gltf) {
        model = gltf.scene;
        var PALETTE = [0x64768c, 0x5a6c81, 0x73869b, 0x51637a];
        var i = 0;
        model.traverse(function (o) {
          if (!o.isMesh) return;
          var mat = new THREE.MeshLambertMaterial({
            color: PALETTE[i++ % PALETTE.length],
            flatShading: false
          });
          o.material = mat;
          o.geometry.computeVertexNormals();
        });
        var box = new THREE.Box3().setFromObject(model);
        var ext = box.getSize(new THREE.Vector3());
        var size = Math.max(ext.x, ext.y, ext.z);
        var center = box.getCenter(new THREE.Vector3());
        model.position.sub(center);
        scene.add(model);
        modelSize = size;
        modelRadius = box.getBoundingSphere(new THREE.Sphere()).radius;
        camera.near = Math.max(1, size / 400);
        camera.far = size * 14;
        camera.updateProjectionMatrix();
        controls.minDistance = size * 0.45;
        controls.maxDistance = size * 3.6;
        fitCamera();
        el.classList.add('is-ready');
      }, undefined, function () {
        el.classList.add('is-fail');
      });

      function resize() {
        var w = holder.clientWidth || 1;
        var h = holder.clientHeight || 1;
        renderer.setSize(w, h, false);
        camera.aspect = w / h;
        camera.updateProjectionMatrix();
      }
      resize();
      if (window.ResizeObserver) new ResizeObserver(resize).observe(holder);
      else window.addEventListener('resize', resize);

      (function loop() {
        requestAnimationFrame(loop);
        controls.update();
        renderer.render(scene, camera);
      })();

      var reset = el.querySelector('.viewer__reset');
      if (reset && !reset.dataset.wired) {
        reset.dataset.wired = '1';
        reset.addEventListener('click', function () {
          if (!model) return;
          fitCamera();
        });
      }
    }
  }
})();








