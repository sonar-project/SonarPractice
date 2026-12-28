# alphaTab (vendored)

Version: see `VERSION` (currently 1.10.0).

Upstream: https://github.com/CoderLine/alphaTab  
License: MPL-2.0 (`LICENSE`)

Runtime copies used by the Qt resource pack live under
`src/ui/web/alphatab/` (JS, Bravura font, SONiVOX soundfont). Keep those in sync
when bumping the version.

`alphaTab.min.js` is the unmodified npm build. alphaTab's `soundfont/sonivox-LICENSE.txt`
is stored here as `soundfont/LICENSE`. SONiVOX is deprecated upstream and leaves the
package with alphaTab 2.0; `default.sf3` replaces it.
