# Release and Maintenance Plan

This page describes the final regular release in the 1.4 series, maintenance
of its LTS lines, and the planned transition to 1.5 development.

## Final regular release in the 1.4 series

The existing **`JH-Toolkit-1.4.1alpha`** tag is the final regular release in
the 1.4 series. The `1.4.x-LTS` line receives security updates only.

The active development branch is currently `1.4.1-dev`, but it will not
produce a 1.4.1 release. At a later, undecided point, the project plans to
rename that branch directly to `1.5.0-dev` to reflect project management and
feature requirements. The rename has not taken place, and no date has been set.

## Release tags from 1.5.0

Starting with 1.5.0, release tags use the conventional `vX.Y.Z` form, such as
`v1.5.0`. This naming plan does not set a date for a 1.5.0 release.

## 1.3 LTS

The `1.3.x-LTS` line is planned for retirement after its pending security
updates are delivered. The update contents and retirement date have not yet
been fixed. Until retirement is announced, treat `1.3.x-LTS` as a maintenance
line rather than a development target.

## WebAssembly exploration

The planned `1.5.0-dev` line will begin experiments with WebAssembly builds.
This is exploratory work: **WebAssembly buildability is not guaranteed today**.
The plan does not establish a supported WebAssembly target or a delivery date.
