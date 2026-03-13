import * as THREE from '../node_modules/three/build/three.module.js';

//Chage default up axis to z
THREE.Object3D.DEFAULT_UP.set(0, 0, 1);

// Get container
const container = document.getElementById("gyro-3d-view");

// Initialize Scene
const scene = new THREE.Scene();
scene.background = new THREE.Color(0x1e1e1e);

// Initialize Camera
const camera = new THREE.PerspectiveCamera(75, 600 / 400, 0.1, 1000);

function setAngledView() {
  camera.position.set(2, 2, 2);
  camera.lookAt(0, 0, 0);
}

function setYAxisView() {
  camera.position.set(0, 4, 1.5);
  camera.lookAt(0, 0, -0.5);
}

//Default angle view:
setAngledView();

// Renderer
const renderer = new THREE.WebGLRenderer({ antialias: true });
renderer.setSize(600, 400);
container.appendChild(renderer.domElement);

/** 3D space grid setup */

// Grid floor
const grid = new THREE.GridHelper(20, 20);
grid.rotation.x = Math.PI / 2;
scene.add(grid);

// Axis helper (X red, Y green, Z blue)
const axes = new THREE.AxesHelper(5);
scene.add(axes);

/** Filler Cube*/

// Cube and its material
const geometry = new THREE.BoxGeometry(1, 1, 1);
const material = new THREE.MeshStandardMaterial({
  color: 0x3DDC97
});

// Add mesh cube to scene
const fcCube = new THREE.Mesh(geometry, material);
scene.add(fcCube);

/** Lighting Section */

const light = new THREE.DirectionalLight(0xffffff, 1);
light.position.set(5, 5, 5);
scene.add(light);

const ambient = new THREE.AmbientLight(0xffffff, 0.4);
scene.add(ambient);

/** Animation Loop */

function animate() {
  requestAnimationFrame(animate);

  // Temporary rotation so it can be seen rotating
  fcCube.rotation.x += 0.01;
  fcCube.rotation.y += 0.01;

  renderer.render(scene, camera);
}

animate();


/** Event listeners so the dropdown value determines the current view displayed */
const viewSelect = document.getElementById("SetCurrentView");

viewSelect.addEventListener("change", (event) => {
  const selected = event.target.value;
  if (selected === "Angled View") {
    setAngledView();
  } else if (selected === "Front (Y Axis) View") {
    setYAxisView();
  }
});