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
setYAxisView();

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

// Current orientation quaternion
let currentQuat = new THREE.Quaternion();

function updateQuaternion(w, x, y, z) {
  currentQuat.set(x, y, z, w);
}

// Example incoming data
const data = { w: 0.923, x: 0.0, y: 0.382, z: 0.0 };

updateQuaternion(data.w, data.x, data.y, data.z);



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

  // To apply the most recent quaternion
  // fcCube.quaternion.copy(currentQuat);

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

/** USB Communication */
function populateSettings(data) {
  if (!data) return;
  document.querySelectorAll("[data-setting]").forEach(el => {
    const key = el.dataset.setting;
    if (data[key] !== undefined) {
      if (el.tagName === "SELECT") {
        setDropdownByText(el, String(data[key]));
      } else {
        el.value = String(data[key]);
      }
    }
  });
}

function updateTelemetry(data) {
  if (!data) return;
  document.querySelectorAll("[data-telemetry]").forEach(el => {
    const key = el.dataset.telemetry;
    if (data[key] !== undefined) {
      const value = data[key];
      if (value === true || value === "True" || value === "true") {
        el.textContent = "Yes";
      } else if (value === false || value === "False" || value === "false") {
        el.textContent = "No";
      } else {
        el.textContent = value;
      }
    }
  });
}


// Debounce helper - waits until user stops firing events for `delay` ms
function debounce(fn, delay) {
  let timer = null;
  return function (...args) {
    clearTimeout(timer);
    timer = setTimeout(() => fn.apply(this, args), delay);
  };
}

function attachUpdateListeners() {
  const fields = document.querySelectorAll("[data-setting]");

  fields.forEach(el => {
    const debouncedUpdate = debounce(sendUpdate, 300); // 300ms after last change

    el.addEventListener("change", () => {
      debouncedUpdate(el);
    })
  });
}

async function sendUpdate(element) {
  const settingKey = element.dataset.setting;
  const newValue = element.value;

  if (element.dataset.lastValue === newValue) return;
  element.dataset.lastValue = newValue;

  // debounce handles the throttling
  console.log("Updating:", settingKey, "=", newValue);
  const response = await window.backendAPI.updateValue(settingKey, newValue);

  if (response && response.ERROR) {
    showError(response.ERROR);
    return;
  }

  console.log("Update response:", response);
}

async function refreshBackendStatus() {
  if (!window.backendAPI) {
    console.error("Backend API not available!");
    return;
  }

  const data = await window.backendAPI.populateAll("GetSetupPortPageData");
  if (!data) return;

  if (data.ERROR) {
    showError(data.ERROR);
    return;
  }

  populateSettings(data.VoltagePageValues);
  updateTelemetry(data.VoltagePageValues);
}

/** ----------Only added stuff past this point during streaming implementation --------------------------------------------------- */
document.addEventListener("DOMContentLoaded", async () => {
  refreshBackendStatus();
  attachUpdateListeners();

  // Register listener
  window.backendAPI.onStreamData((packet) => {
      console.log(Date.now(), "W:", packet.Quaternions?.W, 
                  "X:", packet.Quaternions?.X,
                  "Y:", packet.Quaternions?.Y,
                  "Z:", packet.Quaternions?.Z);
  });

  // start streaming
  console.log("Starting quaternion stream...");
  const started = await window.backendAPI.startStreaming("StartStreamingQuaternionData");
  console.log("startStreaming result:", started);
});

window.addEventListener("pagehide", async () => {
  window.backendAPI.offStreamData();
  console.log("Stopping quaternion stream...");
  const stopped = await window.backendAPI.stopStreaming();
  console.log("stopStreaming result:", stopped);
});

