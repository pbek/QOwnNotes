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
    page.getByRole("button", { name: /Carousel slide \d+ of 26/ }),
  ).toHaveCount(26);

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
