.. _dec-polar_pac-decoder-parameters:

Polar |PAC| Decoder parameters
------------------------------

.. _dec-polar_pac-dec-type:

``--dec-type, -D``
""""""""""""""""""

   :Type: text
   :Allowed values: ``SCL`` ``FANO``
   :Default: ``SCL``
   :Examples: ``--dec-type SCL``

|factory::Decoder::p+type,D|

Description of the allowed values:

+--------------+---------------------------------------------------------------+
| Value        | Description                                                   |
+==============+===============================================================+
| ``SCL``      | Select the |SCL| algorithm from :cite:`Yao2020`.              |
+--------------+---------------------------------------------------------------+
| ``FANO``     | Select the Fano sequential decoding algorithm, to use with    |
|              | the :ref:`dec-polar_pac-dec-delta` and                        |
|              | :ref:`dec-polar_pac-dec-perr-snr` parameters.                 |
+--------------+---------------------------------------------------------------+

.. _dec-polar_pac-dec-implem:

``--dec-implem``
""""""""""""""""

   :Type: text
   :Allowed values: ``NAIVE``
   :Default: ``NAIVE``
   :Examples: ``--dec-implem NAIVE``

|factory::Decoder::p+implem|

Description of the allowed values:

+-----------+--------------------------+
| Value     | Description              |
+===========+==========================+
| ``NAIVE`` | |dec-implem_descr_naive| |
+-----------+--------------------------+

.. |dec-implem_descr_naive| replace:: Select the naive implementation which is
   typically slow.

.. _dec-polar_pac-dec-lists:

``--dec-lists, -L``
"""""""""""""""""""

   :Type: integer
   :Default: ``8``
   :Examples: ``--dec-lists 128``

|factory::Decoder_polar_PAC::p+lists,L|

.. _dec-polar_pac-dec-delta:

``--dec-delta``
"""""""""""""""

   :Type: real number
   :Default: ``1.0``
   :Examples: ``--dec-delta 2.0``

|factory::Decoder_polar_PAC::p+delta|

.. _dec-polar_pac-dec-perr-snr:

``--dec-perr-snr``
""""""""""""""""""

   :Type: real number
   :Default: ``2.35``
   :Examples: ``--dec-perr-snr 2.5``

|factory::Decoder_polar_PAC::p+perr-snr|

The error probabilities are computed once, with the |GA| method, for the given
|SNR|: they do not follow the noise points of the simulation.

References
""""""""""

.. bibliography:: references_dec.bib
   :labelprefix: Pacd-