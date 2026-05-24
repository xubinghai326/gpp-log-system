import fs from "fs";
import path from "path";
import { fileURLToPath } from "url";
import { Workbook, RootTopic, Topic } from "xmind-generator";

const cwd = path.dirname(fileURLToPath(import.meta.url));
const sourceArg = process.argv[2] ?? "xmind-content.json";
const outputArg = process.argv[3] ?? "AI_Agent_Engineering_Platform.xmind";
const markdownArg = process.argv[4] ?? "AI_Agent_Engineering_Platform_Outline.md";
const sourcePath = path.isAbsolute(sourceArg) ? sourceArg : path.join(cwd, sourceArg);
const outputPath = path.isAbsolute(outputArg) ? outputArg : path.join(cwd, outputArg);
const markdownPath = path.isAbsolute(markdownArg) ? markdownArg : path.join(cwd, markdownArg);

function buildTopic(node) {
  const topic = Topic(node.title);
  const children = node.children?.attached ?? [];
  if (children.length > 0) {
    topic.children(children.map(buildTopic));
  }
  return topic;
}

function toMarkdown(node, depth = 0) {
  const indent = "  ".repeat(depth);
  let lines = `${indent}- ${node.title}\n`;
  const children = node.children?.attached ?? [];
  for (const child of children) {
    lines += toMarkdown(child, depth + 1);
  }
  return lines;
}

async function main() {
  const raw = fs.readFileSync(sourcePath, "utf8");
  const data = JSON.parse(raw);
  const root = data.rootTopic;
  const rootChildren = root.children?.attached ?? [];

  const workbook = Workbook(
    RootTopic(root.title)
      .sheetTitle(data.title || root.title)
      .children(rootChildren.map(buildTopic))
  );

  const archiveBuffer = Buffer.from(await workbook.archive());
  fs.writeFileSync(outputPath, archiveBuffer);

  const markdown = `# ${root.title}\n\n` + rootChildren.map((child) => toMarkdown(child, 0)).join("");
  fs.writeFileSync(markdownPath, markdown, "utf8");

  console.log(`Generated: ${outputPath}`);
  console.log(`Generated: ${markdownPath}`);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
