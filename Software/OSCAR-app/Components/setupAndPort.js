import * as THREE from 'three';
import { FBXLoader } from 'three/addons/loaders/FBXLoader.js';
import { MathUtils } from 'three';

// tracks whether we display angles in degrees or radians - default to degrees
let angleMode = "Degrees";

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

function applyCurrentView() {
  const selected = document.getElementById("SetCurrentView")?.value?.trim();
  if (selected && selected.toLowerCase().includes("angled")) {
    setAngledView();
  } else if (selected && selected.toLowerCase().includes("front")) {
    setYAxisView();
  }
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

/** Drone Object */

let droneObject = null;

const loader = new FBXLoader();
const textureLoader = new THREE.TextureLoader();
const originalWarn = console.warn;
console.warn = () => {}; //Suppresses warnings during loading of FBX

loader.load(
  '../models/droneFinal.fbx',
  (fbx) => {
    console.warn = originalWarn; //Ignore material warning
    droneObject = fbx;

    const materials = {
      pinkLight: new THREE.MeshStandardMaterial({
        color: 0xFFD7E6,
        emissive: 0xF8D7E4,
        emissiveIntensity: 0.25,
        roughness: 0.35,
        metalness: 0.12
      }),

      pinkMedium: new THREE.MeshStandardMaterial({
        color: 0xFFB3C7,
        emissive: 0xF6C1D3,
        emissiveIntensity: 0.28,
        roughness: 0.32,
        metalness: 0.14
      }),

      pinkDark: new THREE.MeshStandardMaterial({
        color: 0xD99AAE,
        emissive: 0xE3A4B7,
        emissiveIntensity: 0.22,
        roughness: 0.4,
        metalness: 0.1
      }),

      white: new THREE.MeshStandardMaterial({
        color: 0xFFFFFF,
        emissive: 0xF8F8FF,
        emissiveIntensity: 0.2,
        roughness: 0.15,
        metalness: 0.05
      }),

      darkFrame: new THREE.MeshStandardMaterial({
        color: 0x050505,
        roughness: 0.2,
        metalness: 0.9
      })
    };

    // MESH NAMES //
    /*WingBot_front_LP
      Upper_wing_LP
      propeller_back_LP
      Engine_LP
      kr_front_LP
      WingBot_back_LP
      kr_back_LP
      Bottom_wing_LP
      Bottom_wingD_LP
      Cam_LP
      Body_LP
      connection_LP
      Design
      propeller_Front_LP*/
    droneObject.traverse((child) => {
      if (child.isMesh) {
        const name = child.name.toLowerCase();

        if (name.includes('body')) {
          child.material = materials.pinkMedium;
        } else if (name.includes('wing')) {
          child.material = materials.pinkLight;
        } else if (name.includes('propeller') || name.includes('prop')) {
          child.material = materials.pinkDark;
        } else if (name.includes('connection') || name.includes('cam') || name.includes('design')) {
          child.material = materials.white;
        } else {
          child.material = materials.darkFrame;
        }

        child.castShadow = true;
        child.receiveShadow = true;
      }
    });

    droneObject.scale.setScalar(.05);
    droneObject.rotation.x = -Math.PI / 2;  // corrects Blender Z-up

    // Center at origin
    const box = new THREE.Box3().setFromObject(droneObject);
    const center = box.getCenter(new THREE.Vector3());
    droneObject.position.sub(center);

    scene.add(droneObject);
    animate(); // Only start the loop once the model is loaded
  },
  undefined,          // onProgress (can leave undefined)
  (err) => {
    console.warn = originalWarn; //Restores warnings expect material ones
    console.error('FBX load error:', err);
  }
);

// Current orientation quaternion
let currentQuat = new THREE.Quaternion();

function updateQuaternion(w, x, y, z) {
  currentQuat.set(x, y, z, w);
}

// Helper function to update an element with a value, using a custom formatter
function updateElement(el, value, formatter) {
  if (!el) return;
  el.textContent = (typeof value === 'number' && Number.isFinite(value)) ? formatter(value) : "--";
}

function updateFCInfo(roll, pitch, yaw, heading, temp, pressure) {
  const rollEl     = document.querySelector("[data-telemetry='Roll']");
  const pitchEl    = document.querySelector("[data-telemetry='Pitch']");
  const yawEl      = document.querySelector("[data-telemetry='Yaw']");
  const headingEl  = document.querySelector("[data-telemetry='Heading']");
  const tempEl     = document.querySelector("[data-telemetry='Temp']");
  const pressureEl = document.querySelector("[data-telemetry='Pressure']");

  const angleFormatter = (val) => {
    if (angleMode === "Radians") {
      return (MathUtils.degToRad(val) / Math.PI).toFixed(2) + " π rad";
    }
    return val.toFixed(2) + "°";
  };

  const headingFormatter  = (val) => val.toFixed(2);
  const tempFormatter     = (val) => val.toFixed(1) + " °C";
  const pressureFormatter = (val) => val.toFixed(1) + " Pa";

  updateElement(rollEl, roll, angleFormatter);
  updateElement(pitchEl, pitch, angleFormatter);
  updateElement(yawEl, yaw, angleFormatter);
  updateElement(headingEl, heading, headingFormatter);
  updateElement(tempEl, temp, tempFormatter);
  updateElement(pressureEl, pressure, pressureFormatter);
}

/** Lighting Section */
const light = new THREE.DirectionalLight(0xffffff, 1);
light.position.set(5, 5, 5);
scene.add(light);

const ambient = new THREE.AmbientLight(0xffffff, 0.4);
scene.add(ambient);

/** Animation Loop */

function animate() {
  requestAnimationFrame(animate);

  // To apply the most recent quaternion
  droneObject.quaternion.copy(currentQuat);

  renderer.render(scene, camera);
}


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

function attachOnClickListeners() {
  const buttons = document.querySelectorAll("[data-action]");

  buttons.forEach(btn => {
    btn.addEventListener("click", async () => {
      const actionKey = btn.dataset.action;
      console.log("Button clicked for action:", actionKey);
      const response = await window.backendAPI.updateValue(actionKey, "");
      if (response && response.ERROR) {
        showError(response.ERROR);
      }
    });
  });

}

function attachAngleModeListener() {
  const angleModeSelect = document.getElementById("SelectAngleMode");
  if (!angleModeSelect) return;

  angleModeSelect.addEventListener("change", (event) => {
    const selected = event.target.value;
    console.log("Angle mode changed to:", selected);
    const modeValue = (selected === "Radians") ? "Radians" : "Degrees";
    if (modeValue == "Radians") {
      angleMode = "Radians";
    } else {
      angleMode = "Degrees";
    }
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

  await restoreCachedConfiguration();
  applyCurrentView();
  const data = await window.backendAPI.populateAll("GetSetupPortPageData");
  if (!data){
    showError();
    return;
  }

  if (data.ERROR) {
    showError(data.ERROR);
    return;
  }

  if (!data.SetupPortPageValues) {
    showError();
    return;
  }

  populateSettings(data.SetupPortPageValues);
  await restoreCachedConfiguration();
  applyCurrentView();
  updateTelemetry(data.SetupPortPageValues);
}

/** ----------Only added stuff past this point during streaming implementation --------------------------------------------------- */
document.addEventListener("DOMContentLoaded", async () => {
  try {
    refreshBackendStatus();
    attachUpdateListeners();
    attachOnClickListeners();
    attachAngleModeListener();

    // Register listener for incoming stream data
    window.backendAPI.onStreamData((packet) => {
      try {
        console.log(Date.now(), packet);
        // Update the quaternion with incoming data
        if (packet && packet.Quaternions) {
          updateQuaternion(packet.Quaternions?.W, packet.Quaternions?.X, packet.Quaternions?.Y, packet.Quaternions?.Z);
          updateFCInfo(packet.Quaternions?.Roll, packet.Quaternions?.Pitch, packet.Quaternions?.Yaw, packet.Quaternions?.Heading, packet.Quaternions?.Temp, packet.Quaternions?.Pressure);
        }
      } catch (err) {
        console.error("Error processing stream packet:", err);
      }
    });
    // start streaming
    console.log("Starting quaternion stream...");
    const started = await window.backendAPI.startStreaming("StartStreamingQuaternionData");
    console.log("startStreaming result:", started);
  } catch (err) {
    console.error("Error during DOMContentLoaded setup:", err);
  }
});

window.addEventListener("pagehide", async () => {
  window.backendAPI.offStreamData();
  console.log("Stopping quaternion stream...");
  const stopped = await window.backendAPI.stopStreaming();
  console.log("stopStreaming result:", stopped);
});
