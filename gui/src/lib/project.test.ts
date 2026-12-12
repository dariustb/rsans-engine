import { describe, expect, it } from "vitest";
import { defaultProject, validateForExport, type ProjectFile } from "./project";

function fieldsWithErrors(project: ProjectFile): string[] {
  return validateForExport(project).map((error) => error.field);
}

describe("text colors", () => {
  it("can be left out, for black", () => {
    const fields = fieldsWithErrors(defaultProject());
    expect(fields).not.toContain("header.textColor");
    expect(fields).not.toContain("layout.textColor");
  });

  it("accept #RRGGBB colors", () => {
    const project = defaultProject();
    project.header.textColor = "#FFFFFF";
    project.layout.textColor = "#1a2b3c";
    const fields = fieldsWithErrors(project);
    expect(fields).not.toContain("header.textColor");
    expect(fields).not.toContain("layout.textColor");
  });

  it("report anything else, as the engine does", () => {
    const project = defaultProject();
    project.header.textColor = "white";
    project.layout.textColor = "#FFF";
    const errors = validateForExport(project);
    expect(errors).toContainEqual({ field: "header.textColor", message: "must be a #RRGGBB color, got: white" });
    expect(errors).toContainEqual({ field: "layout.textColor", message: "must be a #RRGGBB color, got: #FFF" });
  });
});
