import * as THREE from '../node_modules/three/build/three.module.js';

// Get container from HTML
const container = document.getElementById("gyro-3d-view");

// Renderer
const renderer = new THREE.WebGLRenderer({ antialias: true });
renderer.setSize(600, 400);
container.appendChild(renderer.domElement);

// Scene
const scene = new THREE.Scene();
scene.background = new THREE.Color(0x222222);

// Camera
const camera = new THREE.PerspectiveCamera(
  75,
  600 / 400,
  0.1,
  1000
);
camera.position.z = 3;

// Cube representing the flight controller
const geometry = new THREE.BoxGeometry(1, 0.2, 1);
const material = new THREE.MeshStandardMaterial({
  color: 0x1789FC
});

const fcCube = new THREE.Mesh(geometry, material);
scene.add(fcCube);

// Lighting
const light = new THREE.DirectionalLight(0xffffff, 1);
light.position.set(5, 5, 5);
scene.add(light);

const ambient = new THREE.AmbientLight(0xffffff, 0.4);
scene.add(ambient);

// Render loop
function animate() {
  requestAnimationFrame(animate);

  renderer.render(scene, camera);
}

animate();