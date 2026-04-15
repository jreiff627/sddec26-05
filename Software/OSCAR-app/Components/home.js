/* CAROUSEL LOGIC */
let currentSlideIndex = 0;

function moveCarousel(n) {
  showSlide(currentSlideIndex += n);
}

function currentSlide(n) {
  showSlide(currentSlideIndex = n);
}

function showSlide(n) {
  const slides = document.querySelectorAll('.carousel-slide');
  const indicators = document.querySelectorAll('.indicator');

  // Wrap around
  if (n >= slides.length) {
    currentSlideIndex = 0;
  } else if (n < 0) {
    currentSlideIndex = slides.length - 1;
  }

  // Hide all slides
  slides.forEach(slide => slide.classList.remove('active'));
  indicators.forEach(ind => ind.classList.remove('active'));

  // Show current slide
  slides[currentSlideIndex].classList.add('active');
  indicators[currentSlideIndex].classList.add('active');
}

/* INITIALIZATION */
// Add event listeners after DOM is loaded
document.addEventListener("DOMContentLoaded", async () => {
  // Carousel button listeners
  document.querySelector('.carousel-btn.prev').addEventListener('click', () => moveCarousel(-1));
  document.querySelector('.carousel-btn.next').addEventListener('click', () => moveCarousel(1));

  // Carousel indicator listeners
  document.querySelectorAll('.indicator').forEach(indicator => {
    indicator.addEventListener('click', (e) => {
      const slideNum = parseInt(e.target.dataset.slide);
      currentSlide(slideNum);
    });
  });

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