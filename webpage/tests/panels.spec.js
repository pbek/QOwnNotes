// @ts-check
import { test, expect } from "./fixtures.js";

test("the overview links to illustrated panel guides", async ({
  page,
  config,
}) => {
  await page.goto(config.baseURL + "/getting-started/overview.html");
  await page.getByRole("link", { name: "Panels", exact: true }).click();
  await expect(page).toHaveURL(/\/panels\/$/);
  await expect(
    page.getByRole("heading", { name: "Working with panels" }),
  ).toBeVisible();

  const propertiesGuide = page
    .getByRole("main")
    .getByRole("link", { name: "Note properties", exact: true });
  await expect(propertiesGuide).toHaveAttribute(
    "href",
    "/panels/note-properties.html",
  );
  await page.goto(config.baseURL + "/panels/note-properties.html");
  await expect(
    page.getByRole("heading", { name: "Note properties" }),
  ).toBeVisible();
  const screenshot = page.getByRole("img", { name: /Note properties panel/ });
  await expect(screenshot).toHaveAttribute(
    "src",
    "/screenshots/panels/note-properties.webp",
  );
  await expect
    .poll(() =>
      screenshot.evaluate(
        (image) => /** @type {HTMLImageElement} */ (image).naturalWidth,
      ),
    )
    .toBeGreaterThan(0);
});

test("the Markdown guide links to the illustrated Saved property views guide", async ({
  page,
  config,
}) => {
  await page.goto(config.baseURL + "/getting-started/markdown.html");
  const guide = page
    .getByRole("main")
    .getByRole("link", { name: "Saved property views panel", exact: true });
  const guidePath = "/panels/saved-property-views.html";
  await expect(guide).toHaveAttribute("href", guidePath);
  await page.goto(config.baseURL + guidePath);
  await expect(
    page.getByRole("heading", { name: "Saved property views", exact: true }),
  ).toBeVisible();
  const screenshot = page.getByRole("img", {
    name: /Saved property views panel/,
  });
  await expect(screenshot).toHaveAttribute(
    "src",
    "/screenshots/panels/saved-property-views.webp",
  );
  await expect
    .poll(() =>
      screenshot.evaluate(
        (image) => /** @type {HTMLImageElement} */ (image).naturalWidth,
      ),
    )
    .toBeGreaterThan(0);
});

test("the Subfolders guide illustrates both browsing modes", async ({
  page,
  config,
}) => {
  await page.goto(config.baseURL + "/panels/subfolders.html");
  await expect(
    page.getByRole("heading", { name: "Note tree mode" }),
  ).toBeVisible();
  for (const [description, filename] of [
    [/Subfolders above a separate Note list/, "subfolders.webp"],
    [/Note tree mode showing Markdown notes/, "note-tree.webp"],
  ]) {
    const screenshot = page.getByRole("img", { name: description });
    await expect(screenshot).toHaveAttribute(
      "src",
      `/screenshots/panels/${filename}`,
    );
    await expect
      .poll(() =>
        screenshot.evaluate(
          (image) => /** @type {HTMLImageElement} */ (image).naturalWidth,
        ),
      )
      .toBeGreaterThan(0);
  }
});
