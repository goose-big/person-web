# person-web

个人项目档案（静态站点），通过 GitHub Pages 发布：<https://goose-big.github.io/person-web/>

## 结构

```
index.html            项目总览（可按方向筛选）
projects/*.html       每个项目一页
assets/css/style.css  全站样式
assets/js/site.js     筛选、代码复制、图片灯箱
assets/img/<slug>/    压缩后的现场图（最长边 1600 px）
assets/code/<slug>/   项目源码副本
```

新增项目：在站点生成脚本的 `content.py` 里加一条记录，重新构建即可，页面、图片压缩与代码入库都会自动完成。

页面为纯静态，无构建依赖、无第三方请求，直接部署在 `main` 分支根目录。
