// @ts-check
import { test, expect } from "./fixtures.js";

test("overview page has image carousel", async ({ page, config }) => {
  await page.goto(config.baseURL + "/getting-started/overview.html");
  await expect(page).toHaveTitle(/Overview.*QOwnNotes/);

  // Check carousel navigation buttons exist
  await expect(
    page.getByRole("button", { name: "Previous visual" }),
  ).toBeVisible();
  await expect(page.getByRole("button", { name: "Next visual" })).toBeVisible();

  // Check carousel slide indicators exist
  await expect(
    page.getByRole("button", { name: /Carousel slide \d+ of 27/ }),
  ).toHaveCount(27);

  const screenshot = page.getByRole("img", { name: "QOwnNotes screenshot" });
  await expect(screenshot).toBeVisible();
  await expect(screenshot).toHaveAttribute(
    "src",
    "/screenshots/screenshot.webp",
  );
  await expect
    .poll(() =>
      screenshot.evaluate(
        (image) => /** @type {HTMLImageElement} */ (image).naturalWidth,
      ),
    )
    .toBeGreaterThan(0);
});

for (const width of [320, 1280]) {
  test(`overview content stays in place during carousel autoplay at ${width}px`, async ({
    page,
    config,
  }) => {
    await page.setViewportSize({ width, height: 800 });
    await page.clock.install();
    await page.goto(config.baseURL + "/getting-started/overview.html");

    const firstSlide = page.getByRole("img", { name: "QOwnNotes screenshot" });
    await expect(firstSlide).toBeVisible();
    await firstSlide.evaluate((image) =>
      /** @type {HTMLImageElement} */ (image).decode(),
    );
    const content = page.getByText("because you own your own notes");
    const contentTop = () =>
      content.evaluate(
        (element) => element.getBoundingClientRect().top + scrollY,
      );
    const initialTop = await contentTop();

    await page.clock.fastForward(6000);
    const nextSlide = page.getByRole("img", {
      name: /a whole note and a heading/i,
    });
    await expect(nextSlide).toBeVisible();
    await nextSlide.evaluate((image) =>
      /** @type {HTMLImageElement} */ (image).decode(),
    );
    await page.clock.runFor(500);

    expect(await contentTop()).toBeCloseTo(initialTop);
  });
}
