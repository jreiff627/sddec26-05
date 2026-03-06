/**Calls a populateAll() function to start the 
 * initial COM port verification because its slow
 */
document.addEventListener("DOMContentLoaded", async () => {
  if (!window.backendAPI) {
    console.error("Backend API not available!");
    return;
  }

  console.log("Verifying COM port...");
  const result = await window.backendAPI.populateAll("GetConnection");

  if (result && result != "{ \"ERROR\": \"No COM Port detected. Consider reconnecting device\" }") {
    console.log("Device connected successfully");
  } else {
    console.warn("Device not found or connection failed");
  }
});