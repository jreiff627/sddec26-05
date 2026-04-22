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

loader.load(
  '../models/droneFinal.fbx',
  (fbx) => {
    droneObject = fbx;

    // Load textures
    const baseColor = textureLoader.load('../models/textures/Copter_BaseColor.png');
    const metallic = textureLoader.load('../models/textures/Copter_Metallic.png');
    const normal = textureLoader.load('../models/textures/Copter_Normal.png');
    const roughness = textureLoader.load('../models/textures/Copter_Roughness.png');

    droneObject.traverse((child) => {
      if (child.isMesh) {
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

        const name = child.name.toLowerCase();

        if (name.includes('body')) {
          child.material = new THREE.MeshPhongMaterial({ map: baseColor, shininess: 80 });
        } else if (name.includes('prop')) {
          child.material = new THREE.MeshPhongMaterial({ map: metallic, shininess: 40 });
        } else if (name.includes('wing')) {
          child.material = new THREE.MeshPhongMaterial({ map: normal, shininess: 40 });
        } else if (name.includes('connection')) {
          child.material = new THREE.MeshPhongMaterial({ map: roughness, shininess: 40 });
        }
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
  if (el && typeof value === 'number') {
    el.textContent = formatter(value);
  } else {
    el.textContent = "--";
  }
}

function updateFCInfo(roll, pitch, yaw, heading) {
  const rollEl = document.querySelector("[data-telemetry='Roll']");
  const pitchEl = document.querySelector("[data-telemetry='Pitch']");
  const yawEl = document.querySelector("[data-telemetry='Yaw']");
  const headingEl = document.querySelector("[data-telemetry='Heading']");

  // Formatter for angles
  const angleFormatter = (val) => {
    if (angleMode === "Radians") {
      return (MathUtils.degToRad(val) / Math.PI).toFixed(2) + " π rad";
    } else {
      return val.toFixed(2) + "°";
    }
  };

  // Formatter for heading
  const headingFormatter = (val) => val.toFixed(2);

  // Update each element
  updateElement(rollEl, roll, angleFormatter);
  updateElement(pitchEl, pitch, angleFormatter);
  updateElement(yawEl, yaw, angleFormatter);
  updateElement(headingEl, heading, headingFormatter);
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

  const data = await window.backendAPI.populateAll("GetSetupPortPageData");
  if (!data) return;

  if (data.ERROR) {
    showError(data.ERROR);
    return;
  }

  populateSettings(data.SetupPortPageValues);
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
          updateFCInfo(packet.Quaternions?.Roll, packet.Quaternions?.Pitch, packet.Quaternions?.Yaw, packet.Quaternions?.Heading);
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
